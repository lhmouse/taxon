// This file is part of TAXON.
// Copyleft 2024-2026, LH_Mouse. All wrongs reserved.

#include "taxon.hpp"
#include <asteria/rocket/ascii_numput.hpp>
#include <asteria/rocket/tinyfmt.hpp>
#include <asteria/rocket/ascii_numget.hpp>
#include <vector>
#include <map>
#include <cmath>
#include <cstdio>
#include <climits>
#include <cfloat>
#include <cuchar>
#if defined __SSE2__
#include <x86intrin.h>
#include <xmmintrin.h>
#endif
#if defined __AVX2__
#include <immintrin.h>
#endif
#if defined __ARM_NEON
#include <arm_neon.h>
#endif
template class ::asteria::variant<TAXON_TYPES_IEZUVAH3_(::taxon::V)>;
template class ::asteria::cow_vector<::taxon::Value>;
template class ::asteria::cow_hashmap<::asteria::phcow_string,
    ::taxon::Value, ::asteria::phcow_string::hash>;
namespace taxon {
namespace {

#if defined __AVX2__

#define TAXON_HAS_SIMD  1
using simd_word_type = __m256i;
using simd_mask_type = uint32_t;

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_load(const void* s) noexcept
  {
    return _mm256_loadu_si256(static_cast<const __m256i*>(s));
  }

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_bcast(unsigned char c) noexcept
  {
    return _mm256_set1_epi8(static_cast<char>(c));
  }

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_cmpeq(simd_word_type x, simd_word_type y) noexcept
  {
    return _mm256_cmpeq_epi8(x, y);
  }

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_cmpgt(simd_word_type x, simd_word_type y) noexcept
  {
    return _mm256_cmpgt_epi8(x, y);
  }

ASTERIA_ALWAYS_INLINE
simd_mask_type
simd_movmask(simd_word_type x) noexcept
  {
    return static_cast<uint32_t>(_mm256_movemask_epi8(x));
  }

ASTERIA_ALWAYS_INLINE
simd_mask_type
simd_tzcnt(simd_mask_type m) noexcept
  {
    return ::asteria::tzcnt32(m);
  }

#elif defined __SSE2__

#define TAXON_HAS_SIMD  1
using simd_word_type = __m128i;
using simd_mask_type = uint32_t;

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_load(const void* s) noexcept
  {
    return _mm_loadu_si128(static_cast<const __m128i*>(s));
  }

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_bcast(unsigned char c) noexcept
  {
    return _mm_set1_epi8(static_cast<char>(c));
  }

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_cmpeq(simd_word_type x, simd_word_type y) noexcept
  {
    return _mm_cmpeq_epi8(x, y);
  }

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_cmpgt(simd_word_type x, simd_word_type y) noexcept
  {
    return _mm_cmplt_epi8(y, x);
  }

ASTERIA_ALWAYS_INLINE
simd_mask_type
simd_movmask(simd_word_type x) noexcept
  {
    return static_cast<uint32_t>(_mm_movemask_epi8(x));
  }

ASTERIA_ALWAYS_INLINE
simd_mask_type
simd_tzcnt(simd_mask_type m) noexcept
  {
    return ::asteria::tzcnt32(0x10000 | m);
  }

#elif defined __ARM_NEON

#define TAXON_HAS_SIMD  1
using simd_word_type = uint8x16_t;
using simd_mask_type = uint64_t;

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_load(const void* s) noexcept
  {
    return vld1q_u8(static_cast<const uint8_t*>(s));
  }

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_bcast(unsigned char c) noexcept
  {
    return vdupq_n_u8(static_cast<char>(c));
  }

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_cmpeq(simd_word_type x, simd_word_type y) noexcept
  {
    return vceqq_u8(x, y);
  }

ASTERIA_ALWAYS_INLINE
simd_word_type
simd_cmpgt(simd_word_type x, simd_word_type y) noexcept
  {
    return vreinterpretq_u8_s8(vcgtq_s8(vreinterpretq_s8_u8(x), vreinterpretq_s8_u8(y)));
  }

ASTERIA_ALWAYS_INLINE
simd_mask_type
simd_movmask(simd_word_type x) noexcept
  {
    return vget_lane_u64(vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(x), 4)), 0);
  }

ASTERIA_ALWAYS_INLINE
simd_mask_type
simd_tzcnt(simd_mask_type m) noexcept
  {
    return ::asteria::tzcnt64(m) >> 2;
  }

#endif  // SIMD

constexpr ASTERIA_ALWAYS_INLINE
bool
is_within(int c, int lo, int hi)
  {
    return (c >= lo) && (c <= hi);
  }

template<typename... Ts>
constexpr ASTERIA_ALWAYS_INLINE
bool
is_any(int c, Ts... accept_set)
  {
    return (... || (c == accept_set));
  }

ASTERIA_ALWAYS_INLINE
void
do_err(Parser_Context& ctx, const char* error)
  {
    if(ctx.error)
      return;

    ctx.c = -1;
    ctx.offset = ctx.saved_offset;
    ctx.error = error;
  }

struct Memory_Source
  {
    const char* bptr;
    const char* sptr;
    const char* eptr;

    constexpr
    Memory_Source() noexcept
      :
        bptr(), sptr(), eptr()
      {
      }

    constexpr
    Memory_Source(const char* s, size_t n) noexcept
      :
        bptr(s), sptr(s), eptr(s + n)
      {
      }

    int
    getc() noexcept
      {
        int r = -1;
        if(this->sptr != this->eptr) {
          r = static_cast<unsigned char>(*(this->sptr));
          this->sptr ++;
        }
        return r;
      }

    size_t
    getn(char* s, size_t n) noexcept
      {
        size_t r = ::std::min(static_cast<size_t>(this->eptr - this->sptr), n);
        if(r != 0) {
          ::memcpy(s, this->sptr, r);
          this->sptr += r;
        }
        return r;
      }

    int64_t
    tell() const noexcept
      {
        return this->sptr - this->bptr;
      }
  };

struct Unified_Source
  {
    ::asteria::tinyfmt* fmt = nullptr;
    Memory_Source* mem = nullptr;
    ::std::FILE* fp = nullptr;

    Unified_Source(::asteria::tinyfmt* b) noexcept
      :
        fmt(b)
      {
      }

    Unified_Source(Memory_Source* m) noexcept
      :
        mem(m)
      {
      }

    Unified_Source(::std::FILE* f) noexcept
      :
        fp(f)
      {
      }

    int
    getc() const
      {
        if(this->mem)
          return this->mem->getc();
        else if(this->fp)
          return ::fgetc(this->fp);
        else
          return this->fmt->getc();
      }

    size_t
    getn(char* s, size_t n) const
      {
        if(this->mem)
          return this->mem->getn(s, n);
        else if(this->fp)
          return ::fread(s, 1, n, this->fp);
        else
          return this->fmt->getn(s, n);
      }

    int64_t
    tell() const
      {
        if(this->mem)
          return this->mem->tell();
        else if(this->fp)
          return ::ftello(this->fp);
        else
          return this->fmt->tell();
      }
  };

struct Unified_Sink
  {
    ::asteria::tinyfmt* fmt = nullptr;
    ::asteria::cow_string* str = nullptr;
    ::asteria::linear_buffer* ln = nullptr;
    ::std::FILE* fp = nullptr;

    Unified_Sink(::asteria::tinyfmt* b) noexcept
      :
        fmt(b)
      {
      }

    Unified_Sink(::asteria::cow_string* s) noexcept
      :
        str(s)
      {
      }

    Unified_Sink(::asteria::linear_buffer* l) noexcept
      :
        ln(l)
      {
      }

    Unified_Sink(::std::FILE* f) noexcept
      :
        fp(f)
      {
      }

    void
    putc(char c) const
      {
        if(this->str)
          this->str->push_back(c);
        else if(this->ln)
          this->ln->putc(c);
        else if(this->fp)
          ::fputc(c, this->fp);
        else
          this->fmt->putc(c);
      }

    void
    putn(const char* s, size_t n) const
      {
        if(this->str)
          this->str->append(s, n);
        else if(this->ln)
          this->ln->putn(s, n);
        else if(this->fp)
          ::fwrite(s, 1, n, this->fp);
        else
          this->fmt->putn(s, n);
      }
  };

ASTERIA_FLATTEN
const ::asteria::phcow_string&
do_intern_string(::std::multimap<size_t, ::asteria::phcow_string>& pool, const char* str, size_t len)
  {
    size_t hval = ::asteria::phcow_string::hasher()(str, len);
    auto range = pool.equal_range(hval);

    // String already exists?
    for(auto it = range.first;  it != range.second;  ++it)
      if((it->second.size() == len) && ::asteria::xmemeq(it->second.data(), str, len))
        return it->second;

    // No. Allocate a new one, while keeping the pool sorted.
    auto it = pool.emplace(hval, ::asteria::cow_string(str, len));
    ASTERIA_ASSERT(it->second.rdhash() == hval);
    return it->second;
  }

void
do_load_next(Parser_Context& ctx, const Unified_Source& usrc)
  {
    ctx.c = usrc.getc();
    if(ctx.c < 0) {
      ctx.eof = true;
      return do_err(ctx, nullptr);
    }

    if(is_within(ctx.c, 0x80, 0xBF))
      return do_err(ctx, "Invalid UTF-8 byte");
    else if(ASTERIA_UNEXPECT(ctx.c > 0x7F)) {
      // Parse a multibyte Unicode character. Only sequences of two, three and
      // four bytes exist, so reject anything else before shifting by the number
      // of leading bits, which would otherwise be undefined.
      uint32_t u8len = ::asteria::lzcnt32((static_cast<uint32_t>(ctx.c) << 24) ^ UINT32_MAX);
      if(u8len > 4)
        return do_err(ctx, "Invalid UTF-8 sequence");

      ctx.c &= (1 << (7 - u8len)) - 1;

      char tbytes[4];
      if(usrc.getn(tbytes, u8len - 1) != u8len - 1) {
        ctx.eof = true;
        return do_err(ctx, "Incomplete UTF-8 sequence");
      }

      for(uint32_t k = 0;  k != u8len - 1;  ++k)
        if(!is_within(static_cast<uint8_t>(tbytes[k]), 0x80, 0xBF))
          return do_err(ctx, "Invalid UTF-8 sequence");
        else {
          ctx.c <<= 6;
          ctx.c |= tbytes[k] & 0x3F;
        }

      if((ctx.c < 0x80)  // overlong
          || (ctx.c < (1 << (u8len * 5 - 4)))  // overlong
          || is_within(ctx.c, 0xD800, 0xDFFF)  // surrogates
          || (ctx.c > 0x10FFFF))
        return do_err(ctx, "Invalid Unicode character");
    }
  }

ASTERIA_FLATTEN
void
do_token(::asteria::cow_string& token, Parser_Context& ctx, const Unified_Source& usrc)
  {
    // Clear the current token and skip whitespace.
    ctx.error = nullptr;
    token.clear();

    if(ctx.c < 0) {
      ctx.saved_offset = usrc.tell();
      do_load_next(ctx, usrc);
      if(ctx.c < 0)
        return;

      // Skip the UTF-8 BOM, if any.
      if((ctx.saved_offset == 0) && (ctx.c == 0xFEFF)) {
        ctx.saved_offset = usrc.tell();
        do_load_next(ctx, usrc);
        if(ctx.c < 0)
          return;
      }
    }

    while(is_any(ctx.c, ' ', '\t', '\r', '\n')) {
      if(usrc.mem) {
        auto tptr = usrc.mem->sptr;
        while(usrc.mem->eptr != tptr) {
          if(!is_any(*tptr, ' ', '\t', '\r', '\n'))
            goto break_found_;
          ++ tptr;

#ifdef TAXON_HAS_SIMD
          while(usrc.mem->eptr - tptr >= static_cast<ptrdiff_t>(sizeof(simd_word_type))) {
            simd_word_type t = simd_load(tptr);
            simd_mask_type mask = simd_movmask(simd_bcast(0xFF))
                                  ^ (simd_movmask(simd_cmpeq(t, simd_bcast(' ')))
                                     | simd_movmask(simd_cmpeq(t, simd_bcast('\t')))
                                     | simd_movmask(simd_cmpeq(t, simd_bcast('\r')))
                                     | simd_movmask(simd_cmpeq(t, simd_bcast('\n'))));
            tptr += simd_tzcnt(mask);
            if(mask != 0)
              goto break_found_;
          }
#endif
        }

  break_found_:
        usrc.mem->sptr = tptr;
      }
      else if(usrc.fp) {
        (void)! ::fscanf(usrc.fp, "%*[ \t\r\n]");
      }

      ctx.saved_offset = usrc.tell();
      do_load_next(ctx, usrc);
      if(ctx.c < 0)
        return;
    }

    switch(ctx.c) {
      case '[':
      case ']':
      case '{':
      case '}':
      case ':':
      case ',':
        // Take each of these characters as a single token; do not attempt to get
        // the next character, as some of these tokens may terminate the input,
        // and the stream may be blocking but we can't really know whether there
        // are more data.
        token.push_back(static_cast<char>(ctx.c));
        ctx.c = -1;
        break;

      case '_':
      case '$':
      case 'A' ... 'Z':
      case 'a' ... 'z':
        // Take an identifier. As in JavaScript, we accept dollar signs in
        // identifiers as an extension.
        do {
          token.push_back(static_cast<char>(ctx.c));
          do_load_next(ctx, usrc);
        }
        while(is_any(ctx.c, '_', '$') || is_within(ctx.c, 'A', 'Z')
              || is_within(ctx.c, 'a', 'z') || is_within(ctx.c, '0', '9'));

        // If the end of input has been reached, `ctx.eof` is set. Clear it, as
        // the token has been terminated properly. Note that we do NOT clear any
        // error which may have been set, such as invalid UTF-8 sequences.
        ASTERIA_ASSERT(token.size() != 0);
        ctx.eof = false;
        break;

      case '+':
      case '-':
        // Take a floating-point number. Strictly, JSON doesn't allow plus signs
        // or leading zeroes, but we accept them as extensions.
        token.push_back(static_cast<char>(ctx.c));
        do_load_next(ctx, usrc);

        if(!is_within(ctx.c, '0', '9'))
          return do_err(ctx, "Invalid number");

        do {  // fallthrough
      case '0' ... '9':
          token.push_back(static_cast<char>(ctx.c));
          do_load_next(ctx, usrc);
        } while(is_within(ctx.c, '0', '9'));

        if(ctx.c == '.') {
          token.push_back(static_cast<char>(ctx.c));
          do_load_next(ctx, usrc);

          if(!is_within(ctx.c, '0', '9'))
            return do_err(ctx, "Invalid number");

          do {
            token.push_back(static_cast<char>(ctx.c));
            do_load_next(ctx, usrc);
          } while(is_within(ctx.c, '0', '9'));
        }

        if(is_any(ctx.c, 'e', 'E')) {
          token.push_back(static_cast<char>(ctx.c));
          do_load_next(ctx, usrc);

          if(is_any(ctx.c, '+', '-')) {
            token.push_back(static_cast<char>(ctx.c));
            do_load_next(ctx, usrc);
          }

          if(!is_within(ctx.c, '0', '9'))
            return do_err(ctx, "Invalid number");

          do {
            token.push_back(static_cast<char>(ctx.c));
            do_load_next(ctx, usrc);
          } while(is_within(ctx.c, '0', '9'));
        }

        // If the end of input has been reached, `ctx.eof` is set. Clear it, as
        // the token has been terminated properly. Note that we do NOT clear any
        // error which may have been set, such as invalid UTF-8 sequences.
        ASTERIA_ASSERT(token.size() != 0);
        ctx.eof = false;
        break;

      case '\"':
        // Take a double-quoted string. When stored in `token`, it shall start
        // with a double-quote character, followed by the decoded string. No
        // terminating double-quote character is appended.
        token.push_back('\"');
        for(;;) {
          if(usrc.mem) {
            auto tptr = usrc.mem->sptr;
            while(usrc.mem->eptr != tptr) {
              if(is_any(*tptr, '\\', '\"') || !is_within(*tptr, 0x20, 0x7E))
                goto escape_found_;
              ++ tptr;

#ifdef TAXON_HAS_SIMD
              while(usrc.mem->eptr - tptr >= static_cast<ptrdiff_t>(sizeof(simd_word_type))) {
                simd_word_type t = simd_load(tptr);
                simd_mask_type mask = simd_movmask(simd_cmpeq(t, simd_bcast('\\')))
                                      | simd_movmask(simd_cmpeq(t, simd_bcast('\"')))
                                      | simd_movmask(simd_cmpgt(simd_bcast(0x20), t))
                                      | simd_movmask(simd_cmpgt(t, simd_bcast(0x7E)));
                tptr += simd_tzcnt(mask);
                if(mask != 0)
                  goto escape_found_;
              }
#endif
            }

  escape_found_:
            if(tptr != usrc.mem->sptr)
              token.append(usrc.mem->sptr, static_cast<size_t>(tptr - usrc.mem->sptr));
            usrc.mem->sptr = tptr;
          }
          else if(usrc.fp) {
            char temp[256];
            size_t len;
            while(::fscanf(usrc.fp, "%255[]-~ !#-[]%zn", temp, &len) == 1) {
              token.append(temp, len);
              if(len < 256)
                break;
            }
          }

          do_load_next(ctx, usrc);
          if(ctx.eof)
            return do_err(ctx, "String not terminated properly");
          else if((ctx.c <= 0x1F) || (ctx.c == 0x7F))
            return do_err(ctx, "Control character not allowed in string");
          else if(ctx.c == '\"')
            break;

          if(ASTERIA_UNEXPECT(ctx.c == '\\')) {
            // Read an escape sequence.
            int next = usrc.getc();
            if(next < 0) {
              ctx.eof = true;
              return do_err(ctx, "Incomplete escape sequence");
            }

            switch(next) {
              case '\\':
              case '\"':
              case '/':
                ctx.c = next;
                break;

              case 'b':
                ctx.c = '\b';
                break;

              case 'f':
                ctx.c = '\f';
                break;

              case 'n':
                ctx.c = '\n';
                break;

              case 'r':
                ctx.c = '\r';
                break;

              case 't':
                ctx.c = '\t';
                break;

              case 'u': {
                // Read the first UTF-16 code unit.
                char temp[16];
                if(usrc.getn(temp, 4) != 4)
                  return do_err(ctx, "Invalid escape sequence");

                ctx.c = 0;
                for(uint32_t k = 0;  k != 4;  ++k) {
                  ctx.c <<= 4;
                  int c = static_cast<uint8_t>(temp[k]);
                  if(is_within(c, '0', '9'))
                    ctx.c |= c - '0';
                  else if(is_within(c, 'A', 'F'))
                    ctx.c |= c - 'A' + 10;
                  else if(is_within(c, 'a', 'f'))
                    ctx.c |= c - 'a' + 10;
                  else
                    return do_err(ctx, "Invalid hexadecimal digit");
                }

                if(is_within(ctx.c, 0xDC00, 0xDFFF))
                  return do_err(ctx, "Dangling UTF-16 trailing surrogate");
                else if(is_within(ctx.c, 0xD800, 0xDBFF)) {
                  // The character was a UTF-16 leading surrogate. Now look for
                  // a trailing one, which must be another `\uXXXX` sequence.
                  if(usrc.getn(temp, 6) != 6)
                    return do_err(ctx, "Missing UTF-16 trailing surrogate");

                  if((temp[0] != '\\') || (temp[1] != 'u'))
                    return do_err(ctx, "Missing UTF-16 trailing surrogate");

                  int ls_value = ctx.c - 0xD800;
                  ctx.c = 0;
                  for(uint32_t k = 2;  k != 6;  ++k) {
                    ctx.c <<= 4;
                    int c = static_cast<uint8_t>(temp[k]);
                    if(is_within(c, '0', '9'))
                      ctx.c |= c - '0';
                    else if(is_within(c, 'A', 'F'))
                      ctx.c |= c - 'A' + 10;
                    else if(is_within(c, 'a', 'f'))
                      ctx.c |= c - 'a' + 10;
                    else
                      return do_err(ctx, "Invalid hexadecimal digit");
                  }

                  if(!is_within(ctx.c, 0xDC00, 0xDFFF))
                    return do_err(ctx, "Missing UTF-16 trailing surrogate");

                  ctx.c = 0x10000 + (ls_value << 10) + (ctx.c - 0xDC00);
                }
                break;
              }

              default:
                return do_err(ctx, "Invalid escape sequence");
            }
          }

          // Move the unescaped character into the token.
          if(ASTERIA_EXPECT(ctx.c <= 0x7F))
            token.push_back(static_cast<char>(ctx.c));
          else {
            char mbs[MB_LEN_MAX];
            ::std::mbstate_t mbst = { };
            size_t mblen = ::std::c32rtomb(mbs, static_cast<char32_t>(ctx.c), &mbst);
            if(static_cast<int>(mblen) < 0)
              return do_err(ctx, "Character not representable in current locale");

            ASTERIA_ASSERT(mblen != 0);
            token.append(mbs, mblen);
          }
        }

        // Drop the terminating quotation mark for simplicity; do not attempt to
        // get the next character, as the stream may be blocking but we can't
        // really know whether there are more data.
        ASTERIA_ASSERT(token.size() != 0);
        ctx.error = nullptr;
        ctx.c = -1;
        break;

      default:
        return do_err(ctx, "Invalid character");
    }
  }

void
do_parse_with(Value& root, Parser_Context& ctx, const Unified_Source& usrc, Options opts)
  {
    // Initialize parser state.
    root.clear();
    ::std::memset(&ctx, 0, sizeof(ctx));
    ctx.c = -1;

    // Break deep recursion with a handwritten stack.
    struct xFrame
      {
        Value* target;
        V_array* psa;
        V_object* pso;
      };

    ::std::vector<xFrame> stack;
    ::asteria::cow_string token;
    ::asteria::ascii_numget numg;
    ::std::multimap<size_t, ::asteria::phcow_string> key_pool;
    Value* pstor = &root;

    do_token(token, ctx, usrc);
    if(ctx.error)
      return;

    if(token.empty())
      return do_err(ctx, "Blank input");

  do_pack_value_loop_:
    if(!(opts & option_bypass_nesting_limit) && (stack.size() > 32))
      return do_err(ctx, "Nesting limit exceeded");

    if(token[0] == '[') {
      // array
      do_token(token, ctx, usrc);
      if(ctx.eof)
        return do_err(ctx, "Array not terminated properly");
      else if(ctx.error)
        return;

      if(token[0] != ']') {
        // open
        auto& frm = stack.emplace_back();
        frm.target = pstor;
        frm.psa = &(pstor->open_array());

        // first
        pstor = &(frm.psa->emplace_back());
        goto do_pack_value_loop_;
      }

      // empty
      pstor->open_array();
    }
    else if(token[0] == '{') {
      // object
      do_token(token, ctx, usrc);
      if(ctx.eof)
        return do_err(ctx, "Object not terminated properly");
      else if(ctx.error)
        return;

      if(token[0] != '}') {
        // open
        auto& frm = stack.emplace_back();
        frm.target = pstor;
        frm.pso = &(pstor->open_object());

        // We are inside an object, so this token must be a key string, followed
        // by a colon, followed by its value.
        if(token[0] != '\"')
          return do_err(ctx, "Missing key string");

        auto emr = frm.pso->try_emplace(do_intern_string(key_pool, token.data() + 1, token.size() - 1));
        ASTERIA_ASSERT(emr.second);

        do_token(token, ctx, usrc);
        if(ctx.error)
          return;
        else if(token[0] != ':')
          return do_err(ctx, "Missing colon");

        do_token(token, ctx, usrc);
        if(ctx.eof)
          return do_err(ctx, "Missing value");
        else if(ctx.error)
          return;

        // first
        pstor = &(emr.first->second);
        goto do_pack_value_loop_;
      }

      // empty
      pstor->open_object();
    }
    else if(is_any(token[0], '+', '-') || is_within(token[0], '0', '9')) {
      // number
      size_t n = numg.parse_DD(token.data(), token.size());
      if(n != token.size())
        return do_err(ctx, "Invalid number");

      numg.cast_D(pstor->open_number(), -DBL_MAX, DBL_MAX);
      if(numg.overflowed())
        return do_err(ctx, "Number out of range");
    }
    else if(token[0] == '\"') {
      // string
      if((opts & option_json_mode) || (token[1] != '$')) {
        // plain
        pstor->open_string().assign(token.data() + 1, token.size() - 1);
      }
      else if((token[2] == 'l') && (token[3] == ':')) {
        // 64-bit integer
        if(token.size() == 4)
          return do_err(ctx, "Missing 64-bit integer");
        else if(numg.parse_I(token.data() + 4, token.size() - 4) != token.size() - 4)
          return do_err(ctx, "Invalid 64-bit integer");

        numg.cast_I(pstor->open_integer(), INT64_MIN, INT64_MAX);
        if(numg.overflowed())
          return do_err(ctx, "64-bit integer value out of range");
      }
      else if((token[2] == 'd') && (token[3] == ':')) {
        // double-precision number
        if(token.size() == 4)
          return do_err(ctx, "Missing double-precision number");
        else if(numg.parse_D(token.data() + 4, token.size() - 4) != token.size() - 4)
          return do_err(ctx, "Invalid double-precision number");

        // Values that are out of range are converted to infinities and are
        // always accepted.
        numg.cast_D(pstor->open_number(), -HUGE_VAL, HUGE_VAL);
      }
      else if((token[2] == 's') && (token[3] == ':')) {
        // annotated string
        pstor->open_string().assign(token.data() + 4, token.size() - 4);
      }
      else if((token[2] == 't') && (token[3] == ':')) {
        // timestamp in milliseconds
        if(token.size() == 4)
          return do_err(ctx, "Missing timestamp");
        else if(numg.parse_I(token.data() + 4, token.size() - 4) != token.size() - 4)
          return do_err(ctx, "Invalid timestamp");

        // The allowed timestamp values are from '1900-01-01T00:00:00.000Z' to
        // '9999-12-31T23:59:59.999Z'.
        int64_t count;
        numg.cast_I(count, -2208988800000, 253402300799999);
        pstor->open_time() = V_time(::std::chrono::milliseconds(count));
        if(numg.overflowed())
          return do_err(ctx, "Timestamp value out of range");
      }
      else if((token[2] == 'h') && (token[3] == ':')) {
        // hex-encoded data
        size_t units = (token.size() - 4) / 2;
        if(units * 2 != token.size() - 4)
          return do_err(ctx, "Invalid hex string");

        auto& bin = pstor->open_binary();
        bin.reserve(units);

        auto bptr = token.data() + 4;
        const auto eptr = token.data() + token.size();
        while(bptr != eptr) {
          uint32_t value = 0;
          for(int k = 0;  k != 2;  ++k) {
            value <<= 4;
            int c = static_cast<uint8_t>(bptr[k]);
            if(is_within(c, '0', '9'))
              value |= static_cast<uint32_t>(c - '0');
            else if(is_within(c, 'A', 'F'))
              value |= static_cast<uint32_t>(c - 'A' + 10);
            else if(is_within(c, 'a', 'f'))
              value |= static_cast<uint32_t>(c - 'a' + 10);
            else
              return do_err(ctx, "Invalid hexadecimal digit");
          }

          bin.push_back(static_cast<uint8_t>(value));
          bptr += 2;
        }
      }
      else if((token[2] == 'b') && (token[3] == ':')) {
        // base64-encoded data
        size_t units = (token.size() - 4) / 4;
        if(units * 4 != token.size() - 4)
          return do_err(ctx, "Invalid base64 string");

        auto& bin = pstor->open_binary();
        bin.reserve(units);

        auto bptr = token.data() + 4;
        const auto eptr = token.data() + token.size();
        bool padded = false;
        while(bptr != eptr) {
          uint32_t value = 0;
          uint32_t out_bytes = 3;
          for(int k = 0;  k != 4;  ++k) {
            value <<= 6;
            int c = static_cast<uint8_t>(bptr[k]);

            // Once a padding character has appeared, everything that follows must
            // also be a padding character. Note that `padded` is not reset, so no
            // further groups are accepted after a group containing padding.
            if(padded && (c != '='))
              return do_err(ctx, "Invalid base64 string");

            if(is_within(c, 'A', 'Z'))
              value |= static_cast<uint32_t>(c - 'A');
            else if(is_within(c, 'a', 'z'))
              value |= static_cast<uint32_t>(c - 'a' + 26);
            else if(is_within(c, '0', '9'))
              value |= static_cast<uint32_t>(c - '0' + 52);
            else if(c == '+')
              value |= 62;
            else if(c == '/')
              value |= 63;
            else if(c == '=') {
              if(k < 2)
                return do_err(ctx, "Invalid base64 string");

              out_bytes --;
              padded = true;
            }
            else
              return do_err(ctx, "Invalid base64 digit");
          }

          uint8_t piece[4];
          ::asteria::store_be<uint32_t>(piece, value << 8);
          bin.append(piece, out_bytes);
          bptr += 4;
        }
      }
      else
        return do_err(ctx, "Unknown type annotator");
    }
    else if(token == "null")
      pstor->clear();
    else if(token == "true")
      pstor->open_boolean() = true;
    else if(token == "false")
      pstor->open_boolean() = false;
    else
      return do_err(ctx, "Invalid token");

    while(!stack.empty()) {
      const auto& frm = stack.back();
      if(frm.psa) {
        // array
        do_token(token, ctx, usrc);
        if(ctx.eof)
          return do_err(ctx, "Array not terminated properly");
        else if(ctx.error)
          return;

        if(token[0] != ']') {
          if(token[0] != ',')
            return do_err(ctx, "Missing comma or closed bracket");

          do_token(token, ctx, usrc);
          if(ctx.eof)
            return do_err(ctx, "Missing value");
          else if(ctx.error)
            return;

          if((token[0] != ']') || !(opts & option_allow_trailing_commas)) {
            // next
            pstor = &(frm.psa->emplace_back());
            goto do_pack_value_loop_;
          }
        }
      }
      else {
        // object
        do_token(token, ctx, usrc);
        if(ctx.eof)
          return do_err(ctx, "Object not terminated properly");
        else if(ctx.error)
          return;

        if(token[0] != '}') {
          if(token[0] != ',')
            return do_err(ctx, "Missing comma or closed brace");

          do_token(token, ctx, usrc);
          if(ctx.eof)
            return do_err(ctx, "Missing key string");
          else if(ctx.error)
            return;

          if((token[0] != '}') || !(opts & option_allow_trailing_commas)) {
            // We are inside an object, so this token must be a key string,
            // followed by a colon, followed by its value.
            if(token[0] != '\"')
              return do_err(ctx, "Missing key string");

            auto emr = frm.pso->try_emplace(do_intern_string(key_pool, token.data() + 1, token.size() - 1));
            if(!emr.second)
              return do_err(ctx, "Duplicate key string");

            do_token(token, ctx, usrc);
            if(ctx.error)
              return;
            else if(token[0] != ':')
              return do_err(ctx, "Missing colon");

            do_token(token, ctx, usrc);
            if(ctx.eof)
              return do_err(ctx, "Missing value");
            else if(ctx.error)
              return;

            // next
            pstor = &(emr.first->second);
            goto do_pack_value_loop_;
          }
        }
      }

      // close
      pstor = frm.target;
      stack.pop_back();
    }
  }

ASTERIA_FLATTEN
void
do_escape_string_utf16(const Unified_Sink& usink, const ::asteria::cow_string& str)
  {
    auto bptr = str.data();
    const auto eptr = str.data() + str.size();
    for(;;) {
      // Get a sequence of characters that require no escaping.
      auto tptr = bptr;
      while(eptr != tptr) {
        if(is_any(*tptr, '\\', '\"', '/') || !is_within(*tptr, 0x20, 0x7E))
          goto break_found_;
        ++ tptr;

#ifdef TAXON_HAS_SIMD
        while(eptr - tptr >= static_cast<ptrdiff_t>(sizeof(simd_word_type))) {
          simd_word_type t = simd_load(tptr);
          simd_mask_type mask = simd_movmask(simd_cmpeq(t, simd_bcast('\\')))
                                | simd_movmask(simd_cmpeq(t, simd_bcast('\"')))
                                | simd_movmask(simd_cmpeq(t, simd_bcast('/')))
                                | simd_movmask(simd_cmpgt(simd_bcast(0x20), t))
                                | simd_movmask(simd_cmpgt(t, simd_bcast(0x7E)));
          tptr += simd_tzcnt(mask);
          if(mask != 0)
            goto break_found_;
        }
#endif
      }

  break_found_:
      if(tptr != bptr)
        usink.putn(bptr, static_cast<size_t>(tptr - bptr));
      bptr = tptr;

      if(bptr == eptr)
        break;

      int next = static_cast<uint8_t>(*(bptr ++));
      switch(next) {
        case '\\':
        case '\"':
        case '/': {
          char temp[2] = { '\\', static_cast<char>(next) };
          usink.putn(temp, 2);
          break;
        }

        case '\b':
          usink.putn("\\b", 2);
          break;

        case '\f':
          usink.putn("\\f", 2);
          break;

        case '\n':
          usink.putn("\\n", 2);
          break;

        case '\r':
          usink.putn("\\r", 2);
          break;

        case '\t':
          usink.putn("\\t", 2);
          break;

        case 0x20 ... 0x21:
        case 0x23 ... 0x2E:
        case 0x30 ... 0x5B:
        case 0x5D ... 0x7E:
          usink.putc(static_cast<char>(next));
          break;

        default: {
          // Read a multibyte character.
          char16_t c16;
          ::std::mbstate_t mbst = { };
          size_t mblen = ::std::mbrtoc16(&c16, tptr, static_cast<size_t>(eptr - tptr), &mbst);
          if(static_cast<int>(mblen) < 0) {
            // The input string is invalid. Consume one byte anyway, but print
            // a replacement character.
            usink.putn("\\uFFFD", 6);
          }
          else if(mblen == 0) {
            // A null byte has been consumed and stored into `c16`.
            usink.putn("\\u0000", 6);
          }
          else {
            // `mblen` bytes have been consumed, converted and stored into `c16`.
            char temp[16] = "\\u1234\\u5678zzz";
            uint32_t tlen = 6;
            for(uint32_t k = 2;  k != 6;  ++k) {
              int c = c16 >> 12;
              c16 = static_cast<uint16_t>(c16 << 4);
              if(c < 10)
                temp[k] = static_cast<char>(c + '0');
              else
                temp[k] = static_cast<char>(c - 10 + 'A');
            }

            if(static_cast<int>(::std::mbrtoc16(&c16, nullptr, 0, &mbst)) == -3) {
              // No input has been consumed, but a trailing surrogate has been
              // stored into `c16`.
              tlen = 12;
              for(uint32_t k = 8;  k != 12;  ++k) {
                int c = c16 >> 12;
                c16 = static_cast<uint16_t>(c16 << 4);
                if(c < 10)
                  temp[k] = static_cast<char>(c + '0');
                else
                  temp[k] = static_cast<char>(c - 10 + 'A');
              }
            }

            usink.putn(temp, tlen);
            bptr = tptr + mblen;
          }
          break;
        }
      }
    }
  }

void
do_print_to(const Unified_Sink& usink, const Value& root, Options opts)
  {
    // Break deep recursion with a handwritten stack.
    struct xFrame
      {
        const V_array* psa;
        V_array::const_iterator ita;
        const V_object* pso;
        V_object::const_iterator ito;
      };

    ::std::vector<xFrame> stack;
    ::asteria::ascii_numput nump;
    const Value* pstor = &root;

  do_unpack_loop_:
    switch(pstor->type()) {
      case t_null:
        usink.putn("null", 4);
        break;

      case t_array:
        if(!pstor->as_array().empty()) {
          // open
          auto& frm = stack.emplace_back();
          frm.psa = &(pstor->as_array());
          frm.ita = frm.psa->begin();
          usink.putc('[');
          pstor = &*(frm.ita);
          goto do_unpack_loop_;
        }

        usink.putn("[]", 2);
        break;

      case t_object:
        if(!pstor->as_object().empty()) {
          // open
          auto& frm = stack.emplace_back();
          frm.pso = &(pstor->as_object());
          frm.ito = frm.pso->begin();
          usink.putn("{\"", 2);
          do_escape_string_utf16(usink, frm.ito->first.rdstr());
          usink.putn("\":", 2);
          pstor = &(frm.ito->second);
          goto do_unpack_loop_;
        }

        usink.putn("{}", 2);
        break;

      case t_boolean:
        nump.put_TB(pstor->as_boolean());
        usink.putn(nump.data(), nump.size());
        break;

      case t_integer:
        if(opts & option_json_mode) {
          // as floating-point number; inaccurate for large values
          nump.put_DD(static_cast<V_number>(pstor->as_integer()));
          usink.putn(nump.data(), nump.size());
        }
        else {
          // precise; annotated
          nump.put_DI(pstor->as_integer());
          usink.putn("\"$l:", 4);
          usink.putn(nump.data(), nump.size());
          usink.putc('\"');
        }
        break;

      case t_number:
        if(::std::isfinite(pstor->as_number())) {
          // finite; unquoted
          nump.put_DD(pstor->as_number());
          usink.putn(nump.data(), nump.size());
        }
        else if(opts & option_json_mode) {
          // invalid; nullified
          usink.putn("null", 4);
        }
        else {
          // non-finite; annotated
          usink.putn("\"$d:", 4);
          nump.put_DD(pstor->as_number());
          usink.putn(nump.data(), nump.size());
          usink.putc('\"');
        }
        break;

      case t_string:
        if((opts & option_json_mode) || (pstor->as_string()[0] != '$')) {
          // general; quoted
          usink.putc('\"');
          do_escape_string_utf16(usink, pstor->as_string());
          usink.putc('\"');
        }
        else {
          // starts with `$`; annotated
          usink.putn("\"$s:", 4);
          do_escape_string_utf16(usink, pstor->as_string());
          usink.putc('\"');
        }
        break;

      case t_binary:
        if(opts & option_json_mode) {
          // invalid; nullified
          usink.putn("null", 4);
        }
        else {
          // annotated
          auto bptr = pstor->as_binary().data();
          const auto eptr = bptr + pstor->as_binary().size();

          bool use_hex = true;
          if(opts & option_bin_as_base64)
            use_hex = false;
          else
            use_hex = (pstor->as_binary().size() <= 4)  // small
                      || ((pstor->as_binary().size() % 4 == 0)
                          && (pstor->as_binary().size() / 4 <= 8));

          if(use_hex) {
            // hex
            usink.putn("\"$h:", 4);

            const auto hex_digit = [](uint64_t b)
              {
                if(b < 10)
                  return static_cast<char>('0' + b);
                else
                  return static_cast<char>('a' + b - 10);
              };

            while(eptr - bptr >= 8) {
              // 8-byte group
              char hex_word[16];
              uint64_t word = ::asteria::load_be<uint64_t>(bptr);
              bptr += 8;

              for(uint32_t t = 0;  t != 16;  ++t) {
                hex_word[t] = hex_digit(word >> 60);
                word <<= 4;
              }

              usink.putn(hex_word, 16);
            }

            if(bptr != eptr) {
              // <=7-byte group
              char hex_word[16];
              uint64_t word = 0;
              size_t nrem = static_cast<size_t>(eptr - bptr);
              for(uint32_t t = 0;  t != nrem;  ++t) {
                word <<= 8;
                word |= static_cast<uint64_t>(*bptr) << (64 - nrem * 8);
                bptr ++;
              }

              for(uint32_t t = 0;  t != nrem * 2;  ++t) {
                hex_word[t] = hex_digit(word >> 60);
                word <<= 4;
              }

              usink.putn(hex_word, nrem * 2);
            }
          }
          else {
            // base64
            usink.putn("\"$b:", 4);

            const auto base64_digit = [](uint32_t b)
              {
                if(b < 26)
                  return static_cast<char>('A' + b);
                else if(b < 52)
                  return static_cast<char>('a' + b - 26);
                else if(b < 62)
                  return static_cast<char>('0' + b - 52);
                else if(b < 63)
                  return '+';
                else
                  return '/';
              };

            while(eptr - bptr >= 3) {
              // 3-byte group
              char b64_word[4];
              uint32_t word = ::asteria::load_be<uint32_t>(bptr);  // use the null terminator!
              bptr += 3;

              for(uint32_t t = 0;  t != 4;  ++t) {
                b64_word[t] = base64_digit(word >> 26);
                word <<= 6;
              }

              usink.putn(b64_word, 4);
            }

            if(bptr != eptr) {
              // 1-byte or 2-byte group
              size_t nrem = static_cast<size_t>(eptr - bptr);
              char b64_word[4] = { 0, 0, '=', '=' };
              uint32_t word = ::asteria::load_be<uint16_t>(bptr);  // use the null terminator!
              bptr += nrem;

              for(uint32_t t = 0;  t != nrem + 1;  ++t) {
                b64_word[t] = base64_digit(word >> 10 & 0x3F);
                word <<= 6;
              }

              usink.putn(b64_word, 4);
            }
          }
          usink.putc('\"');
        }
        break;

      case t_time:
        if(opts & option_json_mode) {
          // invalid; nullified
          usink.putn("null", 4);
        }
        else {
          // annotated
          nump.put_DI(::std::chrono::time_point_cast<::std::chrono::milliseconds>(
                                pstor->as_time()).time_since_epoch().count());
          usink.putn("\"$t:", 4);
          usink.putn(nump.data(), nump.size());
          usink.putc('\"');
        }
        break;

      default:
        ::asteria::sprintf_and_throw<::std::invalid_argument>(
              "taxon::Value: unknown type enumeration `%d`", pstor->type());
    }

    while(!stack.empty()) {
      auto& frm = stack.back();
      if(frm.psa) {
        // array
        if(++ frm.ita != frm.psa->end()) {
          // next
          usink.putc(',');
          pstor = &*(frm.ita);
          goto do_unpack_loop_;
        }

        // end
        usink.putc(']');
      }
      else {
        // object
        if(++ frm.ito != frm.pso->end()) {
          // next
          usink.putn(",\"", 2);
          do_escape_string_utf16(usink, frm.ito->first.rdstr());
          usink.putn("\":", 2);
          pstor = &(frm.ito->second);
          goto do_unpack_loop_;
        }

        // end
        usink.putc('}');
      }

      // close
      stack.pop_back();
    }
  }

}  // namespace

// We assume that a all-bit-zero struct represents the `null` value.
// This is effectively undefined behavior. Don't play with this at home!
alignas(Value) const char null_storage[sizeof(Value)] = { };

void
Value::
do_nonrecursive_destructor() noexcept
  {
#ifdef ASTERIA_DEBUG
    // Attempt to run out of stack in a rather stupid way.
    static char* volatile s_stupid_begin;
    static char* volatile s_stupid_end;

    char stupid[1000] = { };
    s_stupid_begin = stupid;
    s_stupid_end = stupid + sizeof(stupid);

    s_stupid_begin[0] = 1;
    s_stupid_end[-1] = 2;
#endif

    // Break deep recursion with a handwritten stack.
    using bytes_type = ::std::aligned_storage<sizeof(m_stor), sizeof(void*)>::type;
    ::std::vector<bytes_type> stack;

  do_unpack_loop_:
    switch(this->m_stor.index()) {
      case t_array:
        try {
          auto& sa = this->m_stor.mut<V_array>();
          if(sa.unique())
            for(auto it = sa.mut_begin();  it != sa.end();  ++it)
              ::std::swap(stack.emplace_back(), reinterpret_cast<bytes_type&>(it->m_stor));
        }
        catch(::std::exception& stdex)
          { ::std::fprintf(stderr, "WARNING: %s\n", stdex.what());  }
        break;

      case t_object:
        try {
          auto& so = this->m_stor.mut<V_object>();
          if(so.unique())
            for(auto it = so.mut_begin();  it != so.end();  ++it)
              ::std::swap(stack.emplace_back(), reinterpret_cast<bytes_type&>(it->second.m_stor));
        }
        catch(::std::exception& stdex)
          { ::std::fprintf(stderr, "WARNING: %s\n", stdex.what());  }
        break;
    }

    ::asteria::destroy(&(this->m_stor));
    reinterpret_cast<bytes_type&>(this->m_stor) = bytes_type();

    if(!stack.empty()) {
      reinterpret_cast<bytes_type&>(this->m_stor) = stack.back();
      stack.pop_back();
      goto do_unpack_loop_;
    }
  }

void
Value::
parse_with(Parser_Context& ctx, ::asteria::tinyfmt& fmt, Options opts)
  {
    do_parse_with(*this, ctx, &fmt, opts);
  }

void
Value::
parse_with(Parser_Context& ctx, const ::asteria::cow_string& str, Options opts)
  {
    Memory_Source msrc(str.data(), str.size());
    do_parse_with(*this, ctx, &msrc, opts);
  }

void
Value::
parse_with(Parser_Context& ctx, const ::asteria::linear_buffer& ln, Options opts)
  {
    Memory_Source msrc(ln.data(), ln.size());
    do_parse_with(*this, ctx, &msrc, opts);
  }

void
Value::
parse_with(Parser_Context& ctx, const char* str, size_t len, Options opts)
  {
    Memory_Source msrc(str, len);
    do_parse_with(*this, ctx, &msrc, opts);
  }

void
Value::
parse_with(Parser_Context& ctx, const char* str, Options opts)
  {
    Memory_Source msrc(str, ::strlen(str));
    do_parse_with(*this, ctx, &msrc, opts);
  }

void
Value::
parse_with(Parser_Context& ctx, ::std::FILE* fp, Options opts)
  {
    do_parse_with(*this, ctx, fp, opts);
  }

bool
Value::
parse(::asteria::tinyfmt& fmt, Options opts)
  {
    Parser_Context ctx;
    do_parse_with(*this, ctx, &fmt, opts);
    return !ctx.error;
  }

bool
Value::
parse(const ::asteria::cow_string& str, Options opts)
  {
    Parser_Context ctx;
    Memory_Source msrc(str.data(), str.size());
    do_parse_with(*this, ctx, &msrc, opts);
    return !ctx.error;
  }

bool
Value::
parse(const ::asteria::linear_buffer& ln, Options opts)
  {
    Parser_Context ctx;
    Memory_Source msrc(ln.data(), ln.size());
    do_parse_with(*this, ctx, &msrc, opts);
    return !ctx.error;
  }

bool
Value::
parse(const char* str, size_t len, Options opts)
  {
    Parser_Context ctx;
    Memory_Source msrc(str, len);
    do_parse_with(*this, ctx, &msrc, opts);
    return !ctx.error;
  }

bool
Value::
parse(const char* str, Options opts)
  {
    Parser_Context ctx;
    Memory_Source msrc(str, ::strlen(str));
    do_parse_with(*this, ctx, &msrc, opts);
    return !ctx.error;
  }

bool
Value::
parse(::std::FILE* fp, Options opts)
  {
    Parser_Context ctx;
    do_parse_with(*this, ctx, fp, opts);
    return !ctx.error;
  }

void
Value::
print_to(::asteria::tinyfmt& fmt, Options opts) const
  {
    do_print_to(&fmt, *this, opts);
  }

void
Value::
print_to(::asteria::cow_string& str, Options opts) const
  {
    do_print_to(&str, *this, opts);
  }

void
Value::
print_to(::asteria::linear_buffer& ln, Options opts) const
  {
    do_print_to(&ln, *this, opts);
  }

void
Value::
print_to(::std::FILE* fp, Options opts) const
  {
    do_print_to(fp, *this, opts);
  }

::asteria::cow_string
Value::
to_string(Options opts) const
  {
    ::asteria::cow_string str;
    do_print_to(&str, *this, opts);
    return str;
  }

void
Value::
print_to_stderr(Options opts) const
  {
    do_print_to(stderr, *this, opts);
  }

}  // namespace taxon
