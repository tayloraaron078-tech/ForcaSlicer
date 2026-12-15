#include <catch2/catch_test_macros.hpp>

#include "libslic3r/GCode/Md5Header.hpp"
#include "test_utils.hpp"

#include <boost/nowide/fstream.hpp>

#include <ios>
#include <iterator>
#include <string>

using namespace Slic3r;

namespace {

void write_file(const std::string &path, const std::string &content)
{
    boost::nowide::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << content;
}

std::string read_file(const std::string &path)
{
    boost::nowide::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

} // namespace

TEST_CASE("The MD5 header holds the checksum of the rest of the file in lowercase hex", "[Md5Header]")
{
    // MD5 of "abc" (RFC 1321 test suite) and of nothing.
    CHECK(gcode_md5_header("abc") == "; MD5:900150983cd24fb0d6963f7d28e17f72");
    CHECK(gcode_md5_header("") == "; MD5:d41d8cd98f00b204e9800998ecf8427e");
}

TEST_CASE("Adding the MD5 header puts it on the first line, over the file's content", "[Md5Header]")
{
    ScopedTemporaryFile file(".gcode");
    const std::string   body = "G28\nG1 X10 Y10 E1\n";
    write_file(file.path().string(), body);
    add_gcode_md5_header(file.path().string());
    CHECK(read_file(file.path().string()) == gcode_md5_header(body) + "\n" + body);
}

TEST_CASE("Adding the MD5 header again replaces the old one", "[Md5Header]")
{
    ScopedTemporaryFile file(".gcode");
    // A stale header (the file changed after it was written), with a Windows line break.
    const std::string body = "G28\r\nG1 Z5\r\n";
    write_file(file.path().string(), "; MD5:00000000000000000000000000000000\r\n" + body);
    add_gcode_md5_header(file.path().string());
    CHECK(read_file(file.path().string()) == gcode_md5_header(body) + "\n" + body);
    // Twice in a row gives the same file.
    const std::string once = read_file(file.path().string());
    add_gcode_md5_header(file.path().string());
    CHECK(read_file(file.path().string()) == once);
}
