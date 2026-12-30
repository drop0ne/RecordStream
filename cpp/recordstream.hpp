#ifndef RECORDSTREAM_CPP_HPP
#define RECORDSTREAM_CPP_HPP

#include <climits>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <limits>
#include <memory>
#include <new>
#include <string_view>

namespace recordstream {
static_assert(CHAR_BIT == 8 && sizeof(std::size_t) >= 4, "need octets and 32-bit size_t");
inline constexpr std::size_t default_limit = 1048576, max_limit = 67108864;
enum class Status { ok, stop, argument, io, memory, too_long, utf8, nul, overflow };
struct Result {
    Status status = Status::ok;
    std::uint64_t records = 0, bytes = 0, error_offset = 0;
};
struct Record {
    std::uint64_t number, offset;
    std::string_view data;  // Valid only for this callback.
    unsigned eol;           // Number of terminator bytes.
};

namespace detail {
inline Status validate(std::string_view text, Result &result) {
    for (std::size_t i = 0; i < text.size();) {
        const auto first = static_cast<unsigned char>(text[i]);
        if (first > 0 && first < 128) { ++i; continue; }
        result.error_offset = result.bytes + i;
        if (!first) return Status::nul;
        if (first < 0xc2 || first > 0xf4) return Status::utf8;
        const std::size_t width = first < 0xe0 ? 2u : first < 0xf0 ? 3u : 4u;
        if (width > text.size() - i) return Status::utf8;
        const auto second = static_cast<unsigned char>(text[i + 1]);
        if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0) ||
            (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90))
            return Status::utf8;
        for (std::size_t j = 1; j < width; ++j)
            if ((static_cast<unsigned char>(text[i + j]) & 0xc0u) != 0x80u)
                return Status::utf8;
        i += width;
    }
    result.error_offset = 0;
    return Status::ok;
}
}  // namespace detail

// Return true from emit to stop after that record. Callback exceptions propagate.
template<class Emit>
Result read(std::istream &source, std::size_t limit, Emit &&emit) {
    if (!limit || limit > max_limit) return {Status::argument};
    if (source.bad() || (source.fail() && !source.eof())) return {Status::io};
    std::unique_ptr<char[]> line(new (std::nothrow) char[limit + 1]);
    if (!line) return {Status::memory};
    Result r;
    std::size_t n = 0;
    for (;;) {
        int c = std::char_traits<char>::eof();
        try {
            c = source.get();
        } catch (const std::ios_base::failure &) {
            if (source.bad() || !source.eof()) return {Status::io, r.records, r.bytes, r.bytes + n};
        }
        const bool end = c == std::char_traits<char>::eof();
        if (end) {
            if (source.bad() || !source.eof()) return {Status::io, r.records, r.bytes, r.bytes + n};
            if (n == 0) return r;
        } else if (std::numeric_limits<std::uint64_t>::max() - r.bytes <= n) {
            return {Status::overflow, r.records, r.bytes, r.bytes + n};
        }
        if (!end && c != '\n') {
            if (n >= limit && !(n == limit && c == '\r'))
                return {Status::too_long, r.records, r.bytes, r.bytes + limit};
            line[n++] = static_cast<char>(c);
            continue;
        }
        unsigned eol = end ? 0u : 1u;
        if (eol && n && line[n - 1] == '\r') { --n; ++eol; }
        if (n > limit) return {Status::too_long, r.records, r.bytes, r.bytes + limit};
        const Record rec{r.records + 1, r.bytes, {line.get(), n}, eol};
        r.status = detail::validate(rec.data, r);
        if (r.status != Status::ok) return r;
        ++r.records;
        r.bytes += n + eol;
        if (emit(rec)) { r.status = Status::stop; return r; }
        if (end) return r;
        n = 0;
    }
}
}  // namespace recordstream
#endif
