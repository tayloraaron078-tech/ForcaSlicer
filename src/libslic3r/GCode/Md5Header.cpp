#include "Md5Header.hpp"

#include "../Exception.hpp"

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/nowide/fstream.hpp>
#include <boost/system/error_code.hpp>
#include <openssl/md5.h>

#include <array>
#include <cstddef>
#include <ios>
#include <string>

namespace Slic3r {

namespace {

const std::string HEADER_PREFIX = "; MD5:";

// OpenSSL's plain MD5 calls, as bbl_calc_md5() uses: the EVP interface would pull OpenSSL's certificate-store code
// (and Windows' crypt32) into every program that links libslic3r.
class Md5
{
public:
    Md5() { MD5_Init(&m_ctx); }

    void update(const char *data, size_t size)
    {
        if (size > 0)
            MD5_Update(&m_ctx, data, size);
    }

    std::string hex()
    {
        std::array<unsigned char, MD5_DIGEST_LENGTH> digest{};
        MD5_Final(digest.data(), &m_ctx);
        static const char *digits = "0123456789abcdef";
        std::string        out;
        for (unsigned char byte : digest) {
            out += digits[byte >> 4];
            out += digits[byte & 0xf];
        }
        return out;
    }

private:
    MD5_CTX m_ctx;
};

// Where the body starts: after an existing header line, else at the start.
std::streamoff body_start(boost::nowide::ifstream &in)
{
    std::string first;
    std::getline(in, first);
    const bool has_header = in && first.compare(0, HEADER_PREFIX.size(), HEADER_PREFIX) == 0;
    in.clear();
    // getline() dropped the '\n'; the header line is followed by exactly one.
    return has_header ? std::streamoff(first.size() + 1) : 0;
}

} // namespace

std::string gcode_md5_header(const std::string &body)
{
    Md5 md5;
    md5.update(body.data(), body.size());
    return HEADER_PREFIX + md5.hex();
}

void add_gcode_md5_header(const std::string &path)
{
    boost::nowide::ifstream in(path, std::ios::binary);
    if (! in)
        throw RuntimeError("Cannot open G-code file " + path + " to add the MD5 checksum line");
    const std::streamoff start = body_start(in);

    std::array<char, 64 * 1024> buffer{};
    const auto                  copy_body = [&](auto &&sink) {
        in.clear();
        in.seekg(start);
        while (in) {
            in.read(buffer.data(), std::streamsize(buffer.size()));
            sink(buffer.data(), size_t(in.gcount()));
        }
    };

    Md5 md5;
    copy_body([&md5](const char *data, size_t size) { md5.update(data, size); });
    const std::string header = HEADER_PREFIX + md5.hex() + "\n";

    const std::string temp = path + ".md5";
    {
        boost::nowide::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (! out)
            throw RuntimeError("Cannot write " + temp + " to add the MD5 checksum line");
        out.write(header.data(), std::streamsize(header.size()));
        copy_body([&out](const char *data, size_t size) { out.write(data, std::streamsize(size)); });
        out.close();
        if (! out) {
            boost::system::error_code ec;
            boost::filesystem::remove(temp, ec);
            throw RuntimeError("Failed writing " + temp + " to add the MD5 checksum line");
        }
    }
    in.close();
    boost::system::error_code ec;
    boost::filesystem::rename(temp, path, ec);
    if (ec) {
        boost::filesystem::remove(temp, ec);
        throw RuntimeError("Failed replacing " + path + " with its MD5-checked copy");
    }
}

} // namespace Slic3r
