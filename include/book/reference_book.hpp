#pragma once

#include <functional>
#include <iterator>
#include <list>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "book/book_types.hpp"

namespace ts {

// Slow and simple book with standard containers. The fast books are checked
// against this one.
//   orders:  one unordered_map for all stocks, refs are unique across the day
//   levels:  a std::map per side with the best price first, each level is a
//            std::list of orders, oldest first
class ReferenceBook {
public:
    explicit ReferenceBook(size_t stocks = 65536) : books_(stocks) {}

    bool add(Locate locate, OrderRef ref, Side side, Qty shares, Price price) {
        if (shares == 0 || orders_.count(ref) != 0) {
            ++errors_;
            return false;
        }
        Level& level = level_at(locate, side, price);
        level.fifo.push_back({ref, shares});
        level.shares += shares;
        orders_.emplace(ref, Where{locate, side, price, std::prev(level.fifo.end())});
        return true;
    }

    // E and C messages
    bool execute(OrderRef ref, Qty shares) { return reduce(ref, shares); }

    // X, the order keeps its place in the queue
    bool cancel(OrderRef ref, Qty shares) { return reduce(ref, shares); }

    // D
    bool remove(OrderRef ref) {
        auto it = orders_.find(ref);
        if (it == orders_.end()) {
            ++errors_;
            return false;
        }
        erase(it);
        return true;
    }

    // U: the new order goes to the back of the queue. The message has no side, it
    // stays on the side of the old order.
    bool replace(OrderRef old_ref, OrderRef new_ref, Qty shares, Price price) {
        auto it = orders_.find(old_ref);
        if (it == orders_.end()) {
            ++errors_;
            return false;
        }
        const Locate locate = it->second.locate;
        const Side side = it->second.side;
        erase(it);
        return add(locate, new_ref, side, shares, price);
    }

    // copies the n best levels, returns how many
    size_t levels(Locate locate, Side side, size_t n, LevelInfo* out) const {
        const Book& b = books_[locate];
        return side == Side::Buy ? copy_levels(b.bids, n, out) : copy_levels(b.asks, n, out);
    }

    TopOfBook top(Locate locate) const {
        const Book& b = books_[locate];
        TopOfBook t;
        if (!b.bids.empty()) {
            t.bid = b.bids.begin()->first;
            t.bid_shares = b.bids.begin()->second.shares;
        }
        if (!b.asks.empty()) {
            t.ask = b.asks.begin()->first;
            t.ask_shares = b.asks.begin()->second.shares;
        }
        return t;
    }

    bool contains(OrderRef ref) const { return orders_.count(ref) != 0; }

    // where an order is resting
    bool find(OrderRef ref, Locate& locate, Side& side, Price& price) const {
        auto it = orders_.find(ref);
        if (it == orders_.end()) return false;
        locate = it->second.locate;
        side = it->second.side;
        price = it->second.price;
        return true;
    }

    Qty order_shares(OrderRef ref) const {
        auto it = orders_.find(ref);
        return it == orders_.end() ? 0 : it->second.it->shares;
    }

    size_t order_count() const { return orders_.size(); }
    uint64_t errors() const { return errors_; }
    size_t level_count(Locate locate, Side side) const {
        return side == Side::Buy ? books_[locate].bids.size() : books_[locate].asks.size();
    }

    // A level can't be empty, its total has to match its orders, and every order has
    // to point back to it. If there is no such level that's fine.
    bool check_level(Locate locate, Side side, Price price, std::string* why) const {
        const Book& b = books_[locate];
        const Level* level = nullptr;
        if (side == Side::Buy) {
            auto it = b.bids.find(price);
            if (it != b.bids.end()) level = &it->second;
        } else {
            auto it = b.asks.find(price);
            if (it != b.asks.end()) level = &it->second;
        }
        if (level == nullptr) return true;
        if (level->fifo.empty()) return fail(why, "empty level left in the book");
        uint64_t sum = 0;
        for (const Order& o : level->fifo) {
            if (o.shares == 0) return fail(why, "order with zero shares in the book");
            auto where = orders_.find(o.ref);
            if (where == orders_.end() || where->second.price != price || where->second.side != side ||
                where->second.locate != locate) {
                return fail(why, "order map disagrees with the level");
            }
            sum += o.shares;
        }
        if (sum != level->shares) return fail(why, "level total differs from the sum of its orders");
        return true;
    }

    // all levels of all stocks, slow
    bool check_all(std::string* why) const {
        size_t counted = 0;
        for (size_t locate = 0; locate < books_.size(); ++locate) {
            const Book& b = books_[locate];
            for (const auto& entry : b.bids) {
                if (!check_level(static_cast<Locate>(locate), Side::Buy, entry.first, why)) return false;
                counted += entry.second.fifo.size();
            }
            for (const auto& entry : b.asks) {
                if (!check_level(static_cast<Locate>(locate), Side::Sell, entry.first, why)) return false;
                counted += entry.second.fifo.size();
            }
        }
        if (counted != orders_.size()) return fail(why, "orders in levels differ from orders in the map");
        return true;
    }

    // f(ref, shares) for every order at this price, oldest first
    template <class F>
    void for_each_order(Locate locate, Side side, Price price, F f) const {
        const Book& b = books_[locate];
        auto visit = [&](const auto& side_map) {
            auto it = side_map.find(price);
            if (it == side_map.end()) return;
            for (const Order& o : it->second.fifo) f(o.ref, o.shares);
        };
        if (side == Side::Buy) visit(b.bids);
        else visit(b.asks);
    }

private:
    struct Order {
        OrderRef ref;
        Qty shares;
    };
    struct Level {
        std::list<Order> fifo;
        uint64_t shares = 0;
    };
    struct Book {
        std::map<Price, Level, std::greater<Price>> bids;  // highest first
        std::map<Price, Level> asks;                       // lowest first
    };
    struct Where {
        Locate locate;
        Side side;
        Price price;
        std::list<Order>::iterator it;
    };
    using OrderMap = std::unordered_map<OrderRef, Where>;

    Level& level_at(Locate locate, Side side, Price price) {
        Book& b = books_[locate];
        return side == Side::Buy ? b.bids[price] : b.asks[price];
    }

    bool reduce(OrderRef ref, Qty shares) {
        auto it = orders_.find(ref);
        if (it == orders_.end()) {
            ++errors_;
            return false;
        }
        Order& o = *it->second.it;
        if (shares >= o.shares) {
            if (shares > o.shares) ++errors_;
            erase(it);
        } else {
            o.shares -= shares;
            level_at(it->second.locate, it->second.side, it->second.price).shares -= shares;
        }
        return true;
    }

    void erase(OrderMap::iterator it) {
        const Where& w = it->second;
        Book& b = books_[w.locate];
        if (w.side == Side::Buy) {
            erase_from(b.bids, w);
        } else {
            erase_from(b.asks, w);
        }
        orders_.erase(it);
    }

    template <class SideMap>
    static void erase_from(SideMap& side_map, const Where& w) {
        auto level = side_map.find(w.price);
        level->second.shares -= w.it->shares;
        level->second.fifo.erase(w.it);
        if (level->second.fifo.empty()) side_map.erase(level);
    }

    template <class SideMap>
    static size_t copy_levels(const SideMap& side_map, size_t n, LevelInfo* out) {
        size_t i = 0;
        for (auto it = side_map.begin(); it != side_map.end() && i < n; ++it, ++i) {
            out[i] = LevelInfo{it->first, it->second.shares, static_cast<uint32_t>(it->second.fifo.size())};
        }
        return i;
    }

    static bool fail(std::string* why, const char* what) {
        if (why) *why = what;
        return false;
    }

    std::vector<Book> books_;
    OrderMap orders_;
    uint64_t errors_ = 0;
};

}  // namespace ts
