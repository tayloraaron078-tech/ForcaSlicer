#pragma once

#include <string>

namespace Slic3r {

// Whether the custom G-code `gcode` sets a temperature with M<mcode_set_temp_dont_wait> or M<mcode_set_temp_and_wait>
// (or G10 when `include_g10`); temp_out gets the value it sets, -1 when it cannot be read. Defined in GCode.cpp.
bool custom_gcode_sets_temperature(const std::string &gcode, const int mcode_set_temp_dont_wait, const int mcode_set_temp_and_wait,
                                   const bool include_g10, int &temp_out);

} // namespace Slic3r
