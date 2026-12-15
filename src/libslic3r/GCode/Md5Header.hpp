#pragma once

#include <string>

namespace Slic3r {

// Forca: Flashforge firmware and the Forge-X mod for the Adventurer 5M check a G-code file before printing it: its
// first line must be "; MD5:<checksum>", where the checksum is the MD5 of everything after that line, written in
// lowercase hex. A file without it is refused (Forge-X: "MD5 checksum" error at START_PRINT).

// The MD5 header line (without the line break) for a file whose content after the header is `body`.
std::string gcode_md5_header(const std::string &body);

// Puts the header at the top of the G-code file at `path`, replacing one that is already there (a post-processing
// script may have added it before the file changed again). Throws Slic3r::RuntimeError when the file cannot be read
// or written; the file is left as it was then.
void add_gcode_md5_header(const std::string &path);

} // namespace Slic3r
