#pragma once

#include <string>

namespace ts {

// CPU, memory, OS, compiler and flags as markdown. Goes at the top of the results files.
std::string machine_description();

// Linux only, returns false on macOS.
bool pin_this_thread(int core);

}  // namespace ts
