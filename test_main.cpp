// This file is part of TAXON.
// Copyleft 2024-2026, LH_Mouse. All wrongs reserved.

#include "taxon.hpp"
#include <asteria/rocket/tinyfmt_str.hpp>
#include <new>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#undef NDEBUG
#include <assert.h>

::std::size_t alloc_count;

void*
operator new(::std::size_t size)
  {
    void* ptr = ::std::malloc(size);
    if(!ptr)
      ::std::abort();

    ::alloc_count ++;
    return ptr;
  }

void
operator delete(void* ptr) noexcept
  {
    if(!ptr)
      return;

    ::alloc_count --;
    ::std::free(ptr);
  }

void
operator delete(void* ptr, ::std::size_t) noexcept
  {
    operator delete(ptr);
  }

void*
operator new[](::std::size_t size)
  {
    return operator new(size);
  }

void
operator delete[](void* ptr) noexcept
  {
    operator delete(ptr);
  }

void
operator delete[](void* ptr, ::std::size_t) noexcept
  {
    operator delete(ptr);
  }

int
main(void)
  {
    ::setlocale(LC_ALL, "C.UTF-8");
    delete new int;
    ::alloc_count = 0;

    {
      ::taxon::Value val;
      assert(val.type() == ::taxon::t_null);
      assert(val.is_null());
      assert(val.to_string() == "null");
    }

    {
      ::taxon::Value val = nullptr;
      assert(val.type() == ::taxon::t_null);
      assert(val.is_null());
      assert(val.to_string() == "null");
    }

    {
      ::taxon::V_array arr = { 1, &"hello", false };
      ::taxon::Value val = arr;
      assert(val.type() == ::taxon::t_array);
      assert(val.is_array());
      assert(val.as_array().size() == 3);
      assert(val.as_array().at(0).type() == ::taxon::t_integer);
      assert(val.as_array().at(0).as_integer() == 1);
      assert(val.as_array().at(1).type() == ::taxon::t_string);
      assert(val.as_array().at(1).as_string() == "hello");
      assert(val.as_array().at(2).type() == ::taxon::t_boolean);
      assert(val.as_array().at(2).as_boolean() == false);
      assert(val.to_string() == R"(["$l:1","hello",false])");
    }

    {
      ::taxon::V_object obj = { { &"x", 3.5 }, { &"y", &"hello" } };
      ::taxon::Value val = obj;
      assert(val.type() == ::taxon::t_object);
      assert(val.is_object());
      assert(val.as_object().size() == 2);
      assert(val.as_object().at(&"x").type() == ::taxon::t_number);
      assert(val.as_object().at(&"x").as_number() == 3.5);
      assert(val.as_object().at(&"y").type() == ::taxon::t_string);
      assert(val.as_object().at(&"y").as_string() == "hello");
      assert(val.to_string() == R"({"x":3.5,"y":"hello"})"
             || val.to_string() == R"({"y":"hello","x":3.5})");
    }

    {
      ::taxon::Value val = true;
      assert(val.type() == ::taxon::t_boolean);
      assert(val.is_boolean());
      assert(val.as_boolean() == true);
      assert(val.to_string() == "true");

      val.open_integer() = 42;
      assert(val.type() == ::taxon::t_integer);
      assert(val.is_integer());
      assert(val.as_integer() == 42);
    }

    {
      ::taxon::Value val = 0;
      assert(val.type() == ::taxon::t_integer);
      assert(val.is_integer());
      assert(val.as_integer() == 0);
      assert(val.to_string() == R"("$l:0")");

      val.open_number() = -5;
      assert(val.is_number());
      assert(val.as_number() == -5);
    }

    {
      ::taxon::Value val = INT64_MAX;
      assert(val.type() == ::taxon::t_integer);
      assert(val.is_integer());
      assert(val.as_integer() == INT64_MAX);
      assert(val.to_string() == R"("$l:9223372036854775807")");
    }

    {
      ::taxon::Value val = INT64_MIN;
      assert(val.type() == ::taxon::t_integer);
      assert(val.is_integer());
      assert(val.as_integer() == INT64_MIN);
      assert(val.to_string() == R"("$l:-9223372036854775808")");
    }

    {
      ::taxon::Value val = 1.5;
      assert(val.type() == ::taxon::t_number);
      assert(val.is_number());
      assert(val.as_number() == 1.5);
      assert(val.to_string() == "1.5");

      val = &"world";
      assert(val.type() == ::taxon::t_string);
      assert(val.is_string());
      assert(val.as_string() == "world");
      assert(val.as_string_length() == 5);
      assert(::memcmp(val.as_string_c_str(), "world", 6) == 0);
    }

    {
      ::taxon::Value val = ::std::numeric_limits<double>::quiet_NaN();
      assert(val.type() == ::taxon::t_number);
      assert(val.is_number());
      assert(::std::isnan(val.as_number()));
      assert(val.to_string() == R"("$d:nan")");
    }

    {
      ::taxon::Value val = 42;
      assert(val.type() == ::taxon::t_integer);
      assert(val.is_number());
      assert(val.as_number() == 42.0);
      assert(val.type() == ::taxon::t_integer);
      assert(val.to_string() == R"("$l:42")");
    }

    {
      ::taxon::Value val = &"\b\f\n\r\t\x1B\x7F";
      assert(val.type() == ::taxon::t_string);
      assert(val.is_string());
      assert(val.as_string().size() == 7);
      assert(val.as_string() == "\b\f\n\r\t\x1B\x7F");
      assert(val.as_string_length() == 7);
      assert(::memcmp(val.as_string_c_str(), "\b\f\n\r\t\x1B\x7F", 8) == 0);
      assert(val.to_string() == R"("\b\f\n\r\t\u001B\u007F")");

      static constexpr unsigned char bytes[] = "\xFF\x00\xFE\x7F\x80";
      val = ::asteria::cow_bstring(bytes, 5);
      assert(val.is_binary());
      assert(val.as_binary().size() == 5);
      assert(val.as_binary().compare(bytes, 5) == 0);
      assert(val.as_binary_size() == 5);
      assert(::memcmp(val.as_binary_data(), bytes, 5) == 0);
      assert(val.to_string() == R"("$b:/wD+f4A=")");
    }

    {
      static constexpr unsigned char bytes[] =
          "\xc9\x89\x0d\x33\xa3\x9b\x0e\x85\x88\x33\x44\x7c";
      ::taxon::Value val = ::asteria::cow_bstring(bytes, 12);
      assert(val.type() == ::taxon::t_binary);
      assert(val.is_binary());
      assert(val.as_binary().size() == 12);
      assert(val.as_binary().compare(bytes, 12) == 0);
      assert(val.as_binary_size() == 12);
      assert(::memcmp(val.as_binary_data(), bytes, 13) == 0);
      assert(val.to_string() == R"("$h:c9890d33a39b0e858833447c")");

      static constexpr ::std::chrono::milliseconds dur(123456789);
      static constexpr ::std::chrono::system_clock::time_point tp(dur);
      val = tp;
      assert(val.type() == ::taxon::t_time);
      assert(val.is_time());
      assert(val.as_time() == tp);
    }

    {
      static constexpr ::std::chrono::milliseconds dur(123456789);
      static constexpr ::std::chrono::system_clock::time_point tp(dur);
      ::taxon::Value val = tp;
      assert(val.type() == ::taxon::t_time);
      assert(val.is_time());
      assert(val.as_time() == tp);
      assert(val.to_string() == R"("$t:123456789")");

      val = false;
      assert(val.type() == ::taxon::t_boolean);
      assert(val.is_boolean());
      assert(val.as_boolean() == false);
    }

    {
      // `["$s:$meow",{"x":true},12.5,[37,null]]`
      ::taxon::Value val;
      val.open_array().resize(4);
      val.open_array().mut(0) = &"$meow";
      val.open_array().mut(1).open_object().try_emplace(&"x", true);
      val.open_array().mut(2) = 12.5;
      val.open_array().mut(3).open_array().resize(2);
      val.open_array().mut(3).open_array().mut(0) = 37;
      val.open_array().mut(3).open_array().mut(1) = nullptr;
      assert(val.to_string() == R"(["$s:$meow",{"x":true},12.5,["$l:37",null]])");
    }

    {
      ::taxon::Value val;
      assert(!val.parse(&""));
      assert(!val.parse(&"  \t\r\n\t\n\t\r\t"));
      assert(!val.parse(&R"({"a":1,"a":1})"));
    }

    {
      ::taxon::Value val;
      assert(val.parse(&"[]"));
      assert(val.is_array());
      assert(val.as_array().size() == 0);
    }

    {
      ::taxon::Value val;
      assert(val.parse(&"{}"));
      assert(val.is_object());
      assert(val.as_object().size() == 0);
    }

    {
      static constexpr char source[] = R"({"A":"$b:aWVnaHUzQWhndWVqNGVvSg==","B":"$t:987654321"})";
      ::taxon::Value val;
      assert(val.parse(&source));
      assert(val.is_object());
      assert(val.as_object().at(&"A").is_binary());
      assert(val.as_object().at(&"A").as_binary_size() == 16);
      assert(val.as_object().at(&"A").as_binary_size() == 16);
      assert(::std::memcmp(val.as_object().at(&"A").as_binary_data(), "ieghu3Ahguej4eoJ", 17) == 0);
      assert(val.as_object().at(&"B").is_time());
      assert(::std::chrono::time_point_cast<::std::chrono::milliseconds>(
                 val.as_object().at(&"B").as_time()).time_since_epoch().count() == 987654321);
    }

    {
      static constexpr char source[] = R"([ "$h:414345", true	, "$d:-inf",{"y"	:1.5},[1,"\u732b"]])";
      ::taxon::Value val;
      assert(val.parse(&source));
      assert(val.is_array());
      assert(val.as_array().size() == 5);
      assert(val.as_array().at(0).is_binary());
      assert(val.as_array().at(0).as_binary_size() == 3);
      assert(::std::memcmp(val.as_array().at(0).as_binary_data(), "ACE", 4) == 0);
      assert(val.as_array().at(1).is_boolean());
      assert(val.as_array().at(1).as_boolean() == true);
      assert(val.as_array().at(2).is_number());
      assert(val.as_array().at(2).as_number() == -::std::numeric_limits<double>::infinity());
      assert(val.as_array().at(3).is_object());
      assert(val.as_array().at(3).as_object_size() == 1);
      assert(val.as_array().at(3).as_object().at(&"y").is_number());
      assert(val.as_array().at(3).as_object().at(&"y").as_number() == 1.5);
      assert(val.as_array().at(4).is_array());
      assert(val.as_array().at(4).as_array_size() == 2);
      assert(val.as_array().at(4).as_array().at(0).is_number());
      assert(val.as_array().at(4).as_array().at(0).as_number() == 1);
      assert(val.as_array().at(4).as_array().at(1).is_string());
      assert(val.as_array().at(4).as_array().at(1).as_string() == "猫");
    }

    {
      static constexpr char source[] = R"("T\b\f\n\r\t\"\\\/\ud83d\ude02😂")";
      ::taxon::Value val;
      assert(val.parse(&source));
      assert(val.is_string());
      assert(val.as_string_length() == 17);
      assert(::std::memcmp(val.as_string_c_str(), "T\b\f\n\r\t\"\\/😂😂", 18) == 0);
    }

    {
      static constexpr char source[] = R"("причудливый multilingual テスト文字")";
      ::taxon::Value val;
      assert(val.parse(&source));
      assert(val.is_string());
      assert(val.as_string_length() == 51);
      assert(::std::memcmp(val.as_string_c_str(), "причудливый multilingual テスト文字", 52) == 0);
    }

    {
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      val.parse_with(ctx, &"");
      assert(ctx.offset == 0);
      assert(::std::strcmp(ctx.error, "Blank input") == 0);

      val.parse_with(ctx, &R"(#)");
      assert(ctx.offset == 0);
      assert(::std::strcmp(ctx.error, "Invalid character") == 0);

      val.parse_with(ctx, &R"([)");
      assert(ctx.offset == 1);
      assert(::std::strcmp(ctx.error, "Array not terminated properly") == 0);

      val.parse_with(ctx, &R"([1)");
      assert(ctx.offset == 2);
      assert(::std::strcmp(ctx.error, "Array not terminated properly") == 0);

      val.parse_with(ctx, &R"([1,)");
      assert(ctx.offset == 3);
      assert(::std::strcmp(ctx.error, "Missing value") == 0);

      val.parse_with(ctx, &R"([1,])");
      assert(ctx.offset == 3);
      assert(::std::strcmp(ctx.error, "Invalid token") == 0);

      val.parse_with(ctx, &R"({)");
      assert(ctx.offset == 1);
      assert(::std::strcmp(ctx.error, "Object not terminated properly") == 0);

      val.parse_with(ctx, &R"({x)");
      assert(ctx.offset == 1);
      assert(::std::strcmp(ctx.error, "Missing key string") == 0);

      val.parse_with(ctx, &R"({true)");
      assert(ctx.offset == 1);
      assert(::std::strcmp(ctx.error, "Missing key string") == 0);

      val.parse_with(ctx, &R"({"x)");
      assert(ctx.offset == 1);
      assert(::std::strcmp(ctx.error, "String not terminated properly") == 0);

      val.parse_with(ctx, &R"({"x")");
      assert(ctx.offset == 4);
      assert(::std::strcmp(ctx.error, "Missing colon") == 0);

      val.parse_with(ctx, &R"({"x"1)");
      assert(ctx.offset == 4);
      assert(::std::strcmp(ctx.error, "Missing colon") == 0);

      val.parse_with(ctx, &R"({"x":)");
      assert(ctx.offset == 5);
      assert(::std::strcmp(ctx.error, "Missing value") == 0);

      val.parse_with(ctx, &R"({"x":42)");
      assert(ctx.offset == 7);
      assert(::std::strcmp(ctx.error, "Object not terminated properly") == 0);

      val.parse_with(ctx, &R"({"x":42,)");
      assert(ctx.offset == 8);
      assert(::std::strcmp(ctx.error, "Missing key string") == 0);

      val.parse_with(ctx, &R"({"x":42,})");
      assert(ctx.offset == 8);
      assert(::std::strcmp(ctx.error, "Missing key string") == 0);
    }

    {
      // recursion
      ::taxon::Value val;
      constexpr ::std::size_t N = 1000000;
      for(::std::size_t i = 0; i < N; ++i) {
        ::taxon::V_array arr;
        arr.emplace_back(::std::move(val));
        val = ::std::move(arr);
      }

      ::asteria::cow_string str;
      str.append_n(N, '[');
      str.append("null", 4);
      str.append_n(N, ']');
      assert(val.to_string() == str);
    }

    {
      // trailing commas
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      val.parse_with(ctx, &R"([1,2,])");
      assert(ctx.error);

      val.parse_with(ctx, &R"([1,2,])", ::taxon::option_allow_trailing_commas);
      assert(ctx.error == nullptr);

      val.parse_with(ctx, &R"({"x":42,})");
      assert(ctx.error);

      val.parse_with(ctx, &R"({"x":42,})", ::taxon::option_allow_trailing_commas);
      assert(ctx.error == nullptr);
    }

    {
      // A type annotator whose payload is empty shall be rejected, instead of
      // reusing whatever value was parsed last.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      val.parse_with(ctx, &R"("$l:")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing 64-bit integer") == 0));

      val.parse_with(ctx, &R"("$d:")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing double-precision number") == 0));

      val.parse_with(ctx, &R"("$t:")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing timestamp") == 0));

      val.parse_with(ctx, &R"(["$l:123","$d:"])");
      assert(ctx.error);

      val.parse_with(ctx, &R"(["$l:123","$t:"])");
      assert(ctx.error);
    }

    {
      // Padding characters may only appear at the end of a base64 payload.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      val.parse_with(ctx, &R"("$b:AB=C")");
      assert(ctx.error);

      val.parse_with(ctx, &R"("$b:AA==AAAA")");
      assert(ctx.error);

      val.parse_with(ctx, &R"("$b:AAA=")");
      assert(ctx.error == nullptr);
      assert(val.as_binary_size() == 2);
      assert(::std::memcmp(val.as_binary_data(), "\0\0", 2) == 0);
    }

    {
      // Invalid UTF-8 sequences shall be reported rather than skipped over.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;
      static constexpr char source[] = { '[', '1', static_cast<char>(0x80), ']' };
      val.parse_with(ctx, source, sizeof(source));
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid UTF-8 byte") == 0));

      static constexpr char source_2[] = { '"', static_cast<char>(0xFF), '"' };
      val.parse_with(ctx, source_2, sizeof(source_2));
      assert(ctx.error);
    }

    {
      // Base64 output with 1-byte and 2-byte remainders.
      static constexpr unsigned char bytes[] = "\xA0\xA1\xA2\xA3\xA4\xA5\xA6";
      ::taxon::Value val = ::asteria::cow_bstring(bytes, 7);
      assert(val.to_string(::taxon::option_bin_as_base64) == R"("$b:oKGio6Slpg==")");

      val = ::asteria::cow_bstring(bytes, 5);
      assert(val.to_string(::taxon::option_bin_as_base64) == R"("$b:oKGio6Q=")");
    }

    {
      // Number parsing edge cases.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      // Leading zeroes and a leading plus sign are accepted as extensions. A
      // plain number is always stored as a double-precision number.
      assert(val.parse(&"+1.5"));
      assert(val.type() == ::taxon::t_number);
      assert(val.as_number() == 1.5);

      assert(val.parse(&"007"));
      assert(val.type() == ::taxon::t_number);
      assert(val.as_number() == 7);

      // Negative zero is preserved.
      assert(val.parse(&"-0"));
      assert(val.as_number() == 0);
      assert(::std::signbit(val.as_number()));
      assert(val.to_string() == "-0");

      // Extremes of the double-precision range.
      assert(val.parse(&"1.7976931348623157e308"));
      assert(val.as_number() == ::std::numeric_limits<double>::max());
      assert(val.to_string() == "1.7976931348623157e+308");

      assert(val.parse(&"5e-324"));
      assert(val.as_number() == ::std::numeric_limits<double>::denorm_min());

      // Underflow is rounded to zero, while overflow is rejected.
      assert(val.parse(&"1e-999"));
      assert(val.as_number() == 0);

      val.parse_with(ctx, &"1e999");
      assert(ctx.error && (::std::strcmp(ctx.error, "Number out of range") == 0));

      val.parse_with(ctx, &"-1e999");
      assert(ctx.error && (::std::strcmp(ctx.error, "Number out of range") == 0));

      // Malformed numbers.
      assert(!val.parse(&".5"));
      assert(!val.parse(&"+"));
      assert(!val.parse(&"-"));
      assert(!val.parse(&"--1"));
      assert(!val.parse(&"1."));
      assert(!val.parse(&"1e"));
      assert(!val.parse(&"1e+"));
    }

    {
      // 64-bit integer annotations at the limits of the range.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      assert(val.parse(&R"("$l:9223372036854775807")"));
      assert(val.is_integer() && (val.as_integer() == INT64_MAX));
      assert(val.parse(&R"("$l:-9223372036854775808")"));
      assert(val.is_integer() && (val.as_integer() == INT64_MIN));

      val.parse_with(ctx, &R"("$l:9223372036854775808")");
      assert(ctx.error && (::std::strcmp(ctx.error, "64-bit integer value out of range") == 0));

      val.parse_with(ctx, &R"("$l:-9223372036854775809")");
      assert(ctx.error && (::std::strcmp(ctx.error, "64-bit integer value out of range") == 0));

      // Binary and hexadecimal representations.
      assert(val.parse(&R"("$l:0b101")"));
      assert(val.as_integer() == 5);
      assert(val.parse(&R"("$l:-0x7B")"));
      assert(val.as_integer() == -123);
      assert(val.parse(&R"("$l:0x7FFFFFFF")"));
      assert(val.as_integer() == 0x7FFFFFFF);

      // Padding characters are not allowed.
      val.parse_with(ctx, &R"("$l: 1")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid 64-bit integer") == 0));
      val.parse_with(ctx, &R"("$l:1 ")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid 64-bit integer") == 0));
      val.parse_with(ctx, &R"("$l:0x")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid 64-bit integer") == 0));
      val.parse_with(ctx, &R"("$l:1a")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid 64-bit integer") == 0));
    }

    {
      // Double-precision annotations.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      const auto inf = ::std::numeric_limits<double>::infinity();
      assert(val.parse(&R"("$d:inf")"));
      assert(val.is_number() && (val.as_number() == inf));
      assert(val.parse(&R"("$d:Inf")"));
      assert(val.as_number() == inf);
      assert(val.parse(&R"("$d:Infinity")"));
      assert(val.as_number() == inf);
      assert(val.parse(&R"("$d:+Infinity")"));
      assert(val.as_number() == inf);
      assert(val.parse(&R"("$d:-inf")"));
      assert(val.as_number() == -inf);
      assert(val.parse(&R"("$d:-Infinity")"));
      assert(val.as_number() == -inf);
      assert(val.to_string() == R"("$d:-infinity")");

      assert(val.parse(&R"("$d:nan")"));
      assert(::std::isnan(val.as_number()));
      assert(val.parse(&R"("$d:NaN")"));
      assert(::std::isnan(val.as_number()));
      assert(val.parse(&R"("$d:-nan")"));
      assert(::std::isnan(val.as_number()));
      assert(val.parse(&R"("$d:+NaN")"));
      assert(::std::isnan(val.as_number()));
      assert(val.to_string() == R"("$d:nan")");

      // Out-of-range payloads become infinities instead of being rejected.
      assert(val.parse(&R"("$d:1e999")"));
      assert(val.as_number() == inf);
      assert(val.parse(&R"("$d:-1e999")"));
      assert(val.as_number() == -inf);

      // Binary and hexadecimal representations.
      assert(val.parse(&R"("$d:0x1p2")"));
      assert(val.as_number() == 4);
      assert(val.parse(&R"("$d:0b10")"));
      assert(val.as_number() == 2);

      // Invalid payloads.
      val.parse_with(ctx, &R"("$d:abc")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid double-precision number") == 0));
      val.parse_with(ctx, &R"("$d:INF")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid double-precision number") == 0));
    }

    {
      // String escapes and control characters.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      // An embedded null byte does not terminate the string.
      assert(val.parse(&R"("\u0000")"));
      assert(val.is_string() && (val.as_string_length() == 1));
      assert(val.as_string_c_str()[0] == '\0');
      assert(val.to_string() == R"("\u0000")");

      assert(val.parse(&R"("a\u0000b")"));
      assert(val.as_string_length() == 3);
      assert(::std::memcmp(val.as_string_c_str(), "a\0b", 3) == 0);
      assert(val.to_string() == R"("a\u0000b")");

      // The annotator check is applied after unescaping.
      assert(val.parse(&R"("$s:\u0024l:1")"));
      assert(val.as_string() == "$l:1");
      assert(val.to_string() == R"("$s:$l:1")");

      val.parse_with(ctx, &R"("\u0024")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Unknown type annotator") == 0));

      // Smallest and largest supplementary characters.
      assert(val.parse(&R"("\uD800\uDC00")"));
      assert(val.as_string() == "\xF0\x90\x80\x80");
      assert(val.parse(&R"("\uDBFF\uDFFF")"));
      assert(val.as_string() == "\xF4\x8F\xBF\xBF");
      assert(val.to_string() == R"("\uDBFF\uDFFF")");

      // Hexadecimal digits in escapes are case-insensitive.
      assert(val.parse(&R"("\u00e9")"));
      assert(val.as_string() == "\xC3\xA9");
      assert(val.to_string() == R"("\u00E9")");

      // Malformed escapes.
      val.parse_with(ctx, &R"("\x41")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid escape sequence") == 0));
      val.parse_with(ctx, &R"("\u12")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid escape sequence") == 0));
      val.parse_with(ctx, &R"("\u12G4")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid hexadecimal digit") == 0));
      val.parse_with(ctx, &R"("\uD800")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing UTF-16 trailing surrogate") == 0));
      val.parse_with(ctx, &R"("\uDC00")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Dangling UTF-16 trailing surrogate") == 0));
      val.parse_with(ctx, &R"("\uD800\u0041")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing UTF-16 trailing surrogate") == 0));
      val.parse_with(ctx, &R"("\uD800\uD800")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing UTF-16 trailing surrogate") == 0));
      val.parse_with(ctx, &R"("\uD800x")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing UTF-16 trailing surrogate") == 0));

      // Unterminated strings and incomplete escapes.
      val.parse_with(ctx, &R"("abc)");
      assert(ctx.error && (::std::strcmp(ctx.error, "String not terminated properly") == 0));
      val.parse_with(ctx, &R"("abc\)");
      assert(ctx.error && (::std::strcmp(ctx.error, "Incomplete escape sequence") == 0));

      // Raw control characters are not allowed in strings.
      static constexpr char raw_nul[] = { '"', 'a', '\0', '"' };
      val.parse_with(ctx, raw_nul, sizeof(raw_nul));
      assert(ctx.error && (::std::strcmp(ctx.error, "Control character not allowed in string") == 0));

      static constexpr char raw_ctl1[] = { '"', 'a', '\x01', '"' };
      val.parse_with(ctx, raw_ctl1, sizeof(raw_ctl1));
      assert(ctx.error && (::std::strcmp(ctx.error, "Control character not allowed in string") == 0));

      static constexpr char raw_ctl31[] = { '"', 'a', '\x1F', '"' };
      val.parse_with(ctx, raw_ctl31, sizeof(raw_ctl31));
      assert(ctx.error && (::std::strcmp(ctx.error, "Control character not allowed in string") == 0));

      static constexpr char raw_del[] = { '"', 'a', '\x7F', '"' };
      val.parse_with(ctx, raw_del, sizeof(raw_del));
      assert(ctx.error && (::std::strcmp(ctx.error, "Control character not allowed in string") == 0));

      static constexpr char raw_space[] = { '"', 'a', ' ', '"' };
      val.parse_with(ctx, raw_space, sizeof(raw_space));
      assert(ctx.error == nullptr);
      assert(val.is_string() && (val.as_string() == "a "));
    }

    {
      // UTF-8 validation and byte order marks.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      static constexpr char overlong2[] = { '"', static_cast<char>(0xC0), static_cast<char>(0x80), '"' };
      val.parse_with(ctx, overlong2, sizeof(overlong2));
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid Unicode character") == 0));

      static constexpr char overlong3[] = { '"', static_cast<char>(0xE0), static_cast<char>(0x80), static_cast<char>(0x80), '"' };
      val.parse_with(ctx, overlong3, sizeof(overlong3));
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid Unicode character") == 0));

      static constexpr char surrogate[] = { '"', static_cast<char>(0xED), static_cast<char>(0xA0), static_cast<char>(0x80), '"' };
      val.parse_with(ctx, surrogate, sizeof(surrogate));
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid Unicode character") == 0));

      static constexpr char too_large[] = { '"', static_cast<char>(0xF4), static_cast<char>(0x90), static_cast<char>(0x80), static_cast<char>(0x80), '"' };
      val.parse_with(ctx, too_large, sizeof(too_large));
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid Unicode character") == 0));

      static constexpr char lead_f5[] = { '"', static_cast<char>(0xF5), static_cast<char>(0x80), static_cast<char>(0x80), static_cast<char>(0x80), '"' };
      val.parse_with(ctx, lead_f5, sizeof(lead_f5));
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid Unicode character") == 0));

      static constexpr char lead_fe[] = { '"', static_cast<char>(0xFE), '"' };
      val.parse_with(ctx, lead_fe, sizeof(lead_fe));
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid UTF-8 sequence") == 0));

      static constexpr char stray_cont[] = { '"', static_cast<char>(0x80), '"' };
      val.parse_with(ctx, stray_cont, sizeof(stray_cont));
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid UTF-8 byte") == 0));

      static constexpr char truncated[] = { '"', static_cast<char>(0xE4), static_cast<char>(0xB8) };
      val.parse_with(ctx, truncated, sizeof(truncated));
      assert(ctx.error && (::std::strcmp(ctx.error, "Incomplete UTF-8 sequence") == 0));

      static constexpr char bad_cont[] = { '"', static_cast<char>(0xE4), 'A', '"' };
      val.parse_with(ctx, bad_cont, sizeof(bad_cont));
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid UTF-8 sequence") == 0));

      // The largest valid Unicode character is accepted.
      static constexpr char max_char[] = { '"', static_cast<char>(0xF4), static_cast<char>(0x8F), static_cast<char>(0xBF), static_cast<char>(0xBF), '"' };
      val.parse_with(ctx, max_char, sizeof(max_char));
      assert(ctx.error == nullptr);
      assert(val.is_string() && (val.as_string() == "\xF4\x8F\xBF\xBF"));
      assert(val.to_string() == R"("\uDBFF\uDFFF")");

      // A byte order mark is skipped only at the very beginning.
      static constexpr char with_bom[] = "\xEF\xBB\xBF true";
      assert(val.parse(with_bom));
      assert(val.is_boolean() && (val.as_boolean() == true));

      static constexpr char misplaced_bom[] = " \xEF\xBB\xBF true";
      val.parse_with(ctx, misplaced_bom);
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid character") == 0));

      static constexpr char only_bom[] = "\xEF\xBB\xBF";
      val.parse_with(ctx, only_bom);
      assert(ctx.error && (::std::strcmp(ctx.error, "Blank input") == 0));
    }

    {
      // Binary annotations and base64 edge cases.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      // Empty payloads are valid.
      assert(val.parse(&R"("$h:")"));
      assert(val.is_binary() && (val.as_binary_size() == 0));
      assert(val.to_string() == R"("$h:")");
      assert(val.parse(&R"("$b:")"));
      assert(val.is_binary() && (val.as_binary_size() == 0));

      // Hexadecimal digits are case-insensitive; odd lengths are rejected.
      assert(val.parse(&R"("$h:AbCd")"));
      assert(val.as_binary_size() == 2);
      assert(::std::memcmp(val.as_binary_data(), "\xAB\xCD", 2) == 0);
      assert(val.to_string() == R"("$h:abcd")");

      val.parse_with(ctx, &R"("$h:0")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid hex string") == 0));
      val.parse_with(ctx, &R"("$h:ab cd")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid hex string") == 0));
      val.parse_with(ctx, &R"("$h:zz")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid hexadecimal digit") == 0));

      // The full base64 alphabet and valid padding forms.
      assert(val.parse(&R"("$b:+/+/")"));
      assert(val.as_binary_size() == 3);
      assert(::std::memcmp(val.as_binary_data(), "\xFB\xFF\xBF", 3) == 0);

      assert(val.parse(&R"("$b:abcd")"));
      assert(val.as_binary_size() == 3);
      assert(::std::memcmp(val.as_binary_data(), "\x69\xB7\x1D", 3) == 0);

      assert(val.parse(&R"("$b:AA==")"));
      assert(val.as_binary_size() == 1);
      assert(val.as_binary_data()[0] == 0);
      assert(val.parse(&R"("$b:AAAA")"));
      assert(val.as_binary_size() == 3);
      assert(::std::memcmp(val.as_binary_data(), "\0\0\0", 3) == 0);

      // Invalid base64 strings.
      static constexpr const char* bad_b64[] = {
        R"("$b:AB=C")",
        R"("$b:AA==AAAA")",
        R"("$b:A===")",
        R"("$b:====")",
        R"("$b:AA=A")",
        R"("$b:AAAAA")",
        R"("$b:AAAA=")",
      };
      for(const char* src : bad_b64) {
        val.parse_with(ctx, src);
        assert(ctx.error && (::std::strcmp(ctx.error, "Invalid base64 string") == 0));
      }

      val.parse_with(ctx, &R"("$b:!!!!")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid base64 digit") == 0));

      // Encoding selection and output boundaries.
      static constexpr unsigned char bytes4[] = "\xA0\xA1\xA2\xA3";
      val = ::asteria::cow_bstring(bytes4, 4);
      assert(val.to_string() == R"("$h:a0a1a2a3")");

      static constexpr unsigned char bytes5[] = "\xA0\xA1\xA2\xA3\xA4";
      val = ::asteria::cow_bstring(bytes5, 5);
      assert(val.to_string() == R"("$b:oKGio6Q=")");

      static constexpr unsigned char bytes32[] =
          "\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7"
          "\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7";
      val = ::asteria::cow_bstring(bytes32, 32);
      ::asteria::cow_string out = val.to_string();
      assert(out.size() == 69);
      assert(::std::memcmp(out.data(), "\"$h:", 4) == 0);

      static constexpr unsigned char bytes33[] =
          "\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7"
          "\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7"
          "\xA0";
      val = ::asteria::cow_bstring(bytes33, 33);
      out = val.to_string();
      assert(out.size() == 49);
      assert(::std::memcmp(out.data(), "\"$b:", 4) == 0);

      static constexpr unsigned char bytes36[] =
          "\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7"
          "\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7"
          "\xA0\xA1\xA2\xA3";
      val = ::asteria::cow_bstring(bytes36, 36);
      out = val.to_string();
      assert(out.size() == 53);
      assert(::std::memcmp(out.data(), "\"$b:", 4) == 0);

      // Base64 output with all remainders.
      static constexpr unsigned char byte1[] = "\xA0";
      val = ::asteria::cow_bstring(byte1, 1);
      assert(val.to_string(::taxon::option_bin_as_base64) == R"("$b:oA==")");

      static constexpr unsigned char bytes3[] = "\xA0\xA1\xA2";
      val = ::asteria::cow_bstring(bytes3, 3);
      assert(val.to_string(::taxon::option_bin_as_base64) == R"("$b:oKGi")");

      val = ::asteria::cow_bstring(bytes4, 4);
      assert(val.to_string(::taxon::option_bin_as_base64) == R"("$b:oKGiow==")");
    }

    {
      // Timestamp annotations.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      assert(val.parse(&R"("$t:0")"));
      assert(val.is_time());
      assert(val.to_string() == R"("$t:0")");
      assert(val.parse(&R"("$t:-1")"));
      assert(val.to_string() == R"("$t:-1")");
      assert(val.parse(&R"("$t:+1")"));
      assert(val.to_string() == R"("$t:1")");

      // Lower limit of the accepted range.
      assert(val.parse(&R"("$t:-2208988800000")"));
      assert(val.is_time());
      assert(val.to_string() == R"("$t:-2208988800000")");

      val.parse_with(ctx, &R"("$t:-2208988800001")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Timestamp value out of range") == 0));
      val.parse_with(ctx, &R"("$t:253402300800000")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Timestamp value out of range") == 0));

      val.parse_with(ctx, &R"("$t:abc")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid timestamp") == 0));
      val.parse_with(ctx, &R"("$t:1.5")");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid timestamp") == 0));
    }

    {
      // Structural errors, duplicate keys and nesting limits.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      val.parse_with(ctx, &R"([1 2])");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing comma or closed bracket") == 0));
      val.parse_with(ctx, &R"([1,,2])");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid token") == 0));
      val.parse_with(ctx, &R"([1})");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing comma or closed bracket") == 0));
      val.parse_with(ctx, &R"({"a":1 "b":2})");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing comma or closed brace") == 0));
      val.parse_with(ctx, &R"({"a":1])");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing comma or closed brace") == 0));
      val.parse_with(ctx, &R"({"a":1,,"b":2})");
      assert(ctx.error && (::std::strcmp(ctx.error, "Missing key string") == 0));
      val.parse_with(ctx, &R"({"a":1,"b":})");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid token") == 0));
      val.parse_with(ctx, &R"(})");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid token") == 0));
      val.parse_with(ctx, &R"(])");
      assert(ctx.error && (::std::strcmp(ctx.error, "Invalid token") == 0));

      // Duplicate keys, including those that are equivalent after unescaping.
      val.parse_with(ctx, &R"({"a":1,"a":2})");
      assert(ctx.error && (::std::strcmp(ctx.error, "Duplicate key string") == 0));
      val.parse_with(ctx, &R"({"a":1,"\u0061":2})");
      assert(ctx.error && (::std::strcmp(ctx.error, "Duplicate key string") == 0));
      val.parse_with(ctx, &R"({"a":{"b":1,"b":2}})");
      assert(ctx.error && (::std::strcmp(ctx.error, "Duplicate key string") == 0));

      // The same key may appear in sibling objects, and keys are never treated
      // as annotated strings.
      assert(val.parse(&R"({"a":1,"b":{"a":2}})"));
      assert(val.parse(&R"({"$l:1":2})"));
      assert(val.is_object() && (val.as_object_size() == 1));
      assert(val.as_object().at(&"$l:1").is_number());
      assert(val.as_object().at(&"$l:1").as_number() == 2);

      // Nesting limits apply to arrays and objects alike.
      ::asteria::cow_string deep;
      deep.append_n(32, '[');
      deep.append("1", 1);
      deep.append_n(32, ']');
      assert(val.parse(deep));
      assert(val.to_string() == deep);

      deep.clear();
      deep.append_n(33, '[');
      deep.append("1", 1);
      deep.append_n(33, ']');
      val.parse_with(ctx, deep);
      assert(ctx.error && (::std::strcmp(ctx.error, "Nesting limit exceeded") == 0));
      assert(val.parse(deep, ::taxon::option_bypass_nesting_limit));
      assert(val.to_string() == deep);

      deep.clear();
      for(int i = 0; i < 32; ++i)
        deep.append("{\"a\":", 5);
      deep.append("1", 1);
      deep.append_n(32, '}');
      assert(val.parse(deep));
      assert(val.to_string() == deep);

      deep.clear();
      for(int i = 0; i < 33; ++i)
        deep.append("{\"a\":", 5);
      deep.append("1", 1);
      deep.append_n(33, '}');
      val.parse_with(ctx, deep);
      assert(ctx.error && (::std::strcmp(ctx.error, "Nesting limit exceeded") == 0));
      assert(val.parse(deep, ::taxon::option_bypass_nesting_limit));
      assert(val.to_string() == deep);
    }

    {
      // Trailing commas with whitespace, and forms that remain invalid.
      ::taxon::Value val;

      assert(val.parse(&R"([1 , ])", ::taxon::option_allow_trailing_commas));
      assert(val.is_array() && (val.as_array_size() == 1));
      assert(val.as_array().at(0).is_number() && (val.as_array().at(0).as_number() == 1));

      assert(val.parse(&R"({"a":1 , })", ::taxon::option_allow_trailing_commas));
      assert(val.is_object() && (val.as_object_size() == 1));

      assert(!val.parse(&R"([1,,])", ::taxon::option_allow_trailing_commas));
      assert(!val.parse(&R"({"a":1,,})", ::taxon::option_allow_trailing_commas));
    }

    {
      // JSON mode disables type annotators and nullifies non-JSON values.
      ::taxon::Value val;
      assert(val.parse(&R"(["$l:123","$s:abc","$d:nan","$h:00","$t:0"])",
                       ::taxon::option_json_mode));
      assert(val.is_array() && (val.as_array_size() == 5));
      assert(val.as_array().at(0).is_string() && (val.as_array().at(0).as_string() == "$l:123"));
      assert(val.as_array().at(1).is_string() && (val.as_array().at(1).as_string() == "$s:abc"));
      assert(val.as_array().at(2).is_string() && (val.as_array().at(2).as_string() == "$d:nan"));
      assert(val.as_array().at(3).is_string() && (val.as_array().at(3).as_string() == "$h:00"));
      assert(val.as_array().at(4).is_string() && (val.as_array().at(4).as_string() == "$t:0"));
      assert(val.to_string(::taxon::option_json_mode)
             == R"(["$l:123","$s:abc","$d:nan","$h:00","$t:0"])");

      assert(val.parse(&R"("\u0024")", ::taxon::option_json_mode));
      assert(val.is_string() && (val.as_string() == "$"));
      assert(val.to_string(::taxon::option_json_mode) == R"("$")");

      // Values that cannot be represented in JSON are replaced by null.
      static constexpr unsigned char bytes[] = "\x00\xFF";
      val.open_array().resize(6);
      val.open_array().mut(0) = 42;
      val.open_array().mut(1) = ::std::numeric_limits<double>::quiet_NaN();
      val.open_array().mut(2) = ::std::numeric_limits<double>::infinity();
      val.open_array().mut(3) = ::asteria::cow_bstring(bytes, 2);
      val.open_array().mut(4) = ::std::chrono::system_clock::time_point(
                                      ::std::chrono::milliseconds(123));
      val.open_array().mut(5) = &"$foo";
      assert(val.to_string(::taxon::option_json_mode)
             == R"([42,null,null,null,null,"$foo"])");
    }

    {
      // Long strings and whitespace runs crossing SIMD word boundaries.
      ::taxon::Value val;
      ::taxon::Parser_Context ctx;

      ::asteria::cow_string raw;
      raw.append_n(31, 'a');
      raw.append("\xC3\xA9", 2);
      raw.append("\xE7\x8C\xAB", 3);
      raw.append("\xF0\x9F\x98\x82", 4);
      raw.append("\b\f\n\r\t\"\\/\x7F", 9);
      raw.append_n(70, 'z');

      val = raw;
      ::asteria::cow_string printed = val.to_string();
      for(::std::size_t i = 0; i < printed.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(printed[i]);
        assert((c >= 0x20) && (c <= 0x7E));
      }

      ::taxon::Value parsed;
      assert(parsed.parse(printed));
      assert(parsed.is_string() && (parsed.as_string() == raw));

      ::asteria::cow_string source;
      source.push_back('"');
      source.append_n(31, 'a');
      source.append("\xC3\xA9\xE7\x8C\xAB\xF0\x9F\x98\x82", 9);
      source.append_n(40, 'b');
      source.push_back('"');
      assert(parsed.parse(source));
      assert(parsed.is_string());

      ::asteria::cow_string expected;
      expected.append_n(31, 'a');
      expected.append("\xC3\xA9\xE7\x8C\xAB\xF0\x9F\x98\x82", 9);
      expected.append_n(40, 'b');
      assert(parsed.as_string() == expected);

      static constexpr char ws_chars[] = " \t\r\n";
      ::asteria::cow_string ws;
      for(::std::size_t i = 0; i < 67; ++i)
        ws.push_back(ws_chars[i % 4]);
      ws.push_back('[');
      for(::std::size_t i = 0; i < 67; ++i)
        ws.push_back(ws_chars[i % 4]);
      ws.push_back('1');
      for(::std::size_t i = 0; i < 67; ++i)
        ws.push_back(ws_chars[i % 4]);
      ws.push_back(',');
      for(::std::size_t i = 0; i < 67; ++i)
        ws.push_back(ws_chars[i % 4]);
      ws.push_back('2');
      for(::std::size_t i = 0; i < 67; ++i)
        ws.push_back(ws_chars[i % 4]);
      ws.push_back(']');
      parsed.parse_with(ctx, ws);
      assert(ctx.error == nullptr);
      assert(parsed.is_array() && (parsed.as_array_size() == 2));
      assert(parsed.as_array().at(0).is_number() && (parsed.as_array().at(0).as_number() == 1));
      assert(parsed.as_array().at(1).is_number() && (parsed.as_array().at(1).as_number() == 2));
    }

    {
      // All input and output overloads.
      static constexpr char source[] = R"({"x":[1,true,"$s:hi"],"y":null})";
      ::taxon::Value val;
      assert(val.parse(source));
      ::asteria::cow_string expected = val.to_string();

      ::asteria::cow_string str(&source);
      ::taxon::Value val2;
      assert(val2.parse(str));
      assert(val2.to_string() == expected);

      ::asteria::linear_buffer ln;
      ln.putn(source, sizeof(source) - 1);
      assert(val2.parse(ln));
      assert(val2.to_string() == expected);

      ::asteria::tinyfmt_str fmt{::asteria::cow_string(&source)};
      assert(val2.parse(fmt));
      assert(val2.to_string() == expected);

      ::std::FILE* fp = ::std::tmpfile();
      assert(fp != nullptr);
      assert(::std::fwrite(source, 1, sizeof(source) - 1, fp) == sizeof(source) - 1);
      ::std::rewind(fp);
      assert(val2.parse(fp));
      ::std::fclose(fp);
      assert(val2.to_string() == expected);

      ::asteria::cow_string out_str;
      val.print_to(out_str);
      assert(out_str == expected);

      ::asteria::linear_buffer out_ln;
      val.print_to(out_ln);
      assert(out_ln.size() == expected.size());
      assert(::std::memcmp(out_ln.data(), expected.data(), expected.size()) == 0);

      ::asteria::tinyfmt_str out_fmt;
      val.print_to(out_fmt);
      assert(out_fmt.get_string() == expected);

      ::std::FILE* fp2 = ::std::tmpfile();
      assert(fp2 != nullptr);
      val.print_to(fp2);
      ::std::fflush(fp2);
      ::std::rewind(fp2);
      char buffer[64];
      size_t nread = ::std::fread(buffer, 1, sizeof(buffer), fp2);
      ::std::fclose(fp2);
      assert(nread == expected.size());
      assert(::std::memcmp(buffer, expected.data(), nread) == 0);
    }

    // leak check
    assert(::alloc_count == 0);
  }
