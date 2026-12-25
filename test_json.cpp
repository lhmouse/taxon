// This file is part of TAXON.
// Copyleft 2024-2026, LH_Mouse. All wrongs reserved.

#include "taxon.hpp"
#include <clocale>
#include <cstddef>
#include <limits>
#undef NDEBUG
#include <assert.h>

int
main(void)
  {
    ::std::setlocale(LC_ALL, "C.UTF-8");

    // A document that uses only strict JSON (RFC 8259) constructs. Since JSON
    // mode disables type annotators, strings that begin with `$` are preserved
    // as plain strings.
    static constexpr char source[] = R"taxon(
      {
        "null": null,
        "true": true,
        "false": false,
        "integer": 42,
        "negative": -17,
        "fraction": 3.14159,
        "exponent": 1.25e+3,
        "subnormal": 5e-324,
        "plain": "hello world",
        "escaped": "\"\\\/\b\f\n\r\t",
        "unicode": "\u732B\uD83D\uDE02",
        "nonascii": "猫😂",
        "annotated": "$l:123",
        "empty_array": [],
        "empty_object": {},
        "array": [null, true, false, 0, -0.5, 1e2, "", "$s:hi", [], {}],
        "object": {
          "nested": {"x": [1, 2, 3]},
          "dollar": "$",
          "slashes": "a/b"
        }
      }
    )taxon";
    ::taxon::Value val;
    ::taxon::Parser_Context ctx;
    val.parse_with(ctx, source, sizeof(source) - 1, ::taxon::option_json_mode);
    assert(ctx.error == nullptr);
    assert(val.is_object() && (val.as_object_size() == 17));

    const auto& obj = val.as_object();
    assert(obj.at(&"null").is_null());
    assert(obj.at(&"true").is_boolean() && (obj.at(&"true").as_boolean() == true));
    assert(obj.at(&"false").is_boolean() && (obj.at(&"false").as_boolean() == false));
    assert(obj.at(&"integer").is_number() && (obj.at(&"integer").as_number() == 42));
    assert(obj.at(&"negative").is_number() && (obj.at(&"negative").as_number() == -17));
    assert(obj.at(&"fraction").is_number() && (obj.at(&"fraction").as_number() == 3.14159));
    assert(obj.at(&"exponent").is_number() && (obj.at(&"exponent").as_number() == 1250));
    assert(obj.at(&"subnormal").is_number()
           && (obj.at(&"subnormal").as_number() == ::std::numeric_limits<double>::denorm_min()));
    assert(obj.at(&"plain").is_string() && (obj.at(&"plain").as_string() == "hello world"));
    assert(obj.at(&"escaped").is_string()
           && (obj.at(&"escaped").as_string() == "\"\\/\b\f\n\r\t"));
    assert(obj.at(&"unicode").is_string() && (obj.at(&"unicode").as_string() == "猫😂"));
    assert(obj.at(&"nonascii").is_string() && (obj.at(&"nonascii").as_string() == "猫😂"));
    assert(obj.at(&"annotated").is_string() && (obj.at(&"annotated").as_string() == "$l:123"));
    assert(obj.at(&"empty_array").is_array() && (obj.at(&"empty_array").as_array_size() == 0));
    assert(obj.at(&"empty_object").is_object() && (obj.at(&"empty_object").as_object_size() == 0));

    const auto& arr = obj.at(&"array").as_array();
    assert(arr.size() == 10);
    assert(arr.at(0).is_null());
    assert(arr.at(1).is_boolean() && (arr.at(1).as_boolean() == true));
    assert(arr.at(2).is_boolean() && (arr.at(2).as_boolean() == false));
    assert(arr.at(3).is_number() && (arr.at(3).as_number() == 0));
    assert(arr.at(4).is_number() && (arr.at(4).as_number() == -0.5));
    assert(arr.at(5).is_number() && (arr.at(5).as_number() == 100));
    assert(arr.at(6).is_string() && (arr.at(6).as_string() == ""));
    assert(arr.at(7).is_string() && (arr.at(7).as_string() == "$s:hi"));
    assert(arr.at(8).is_array() && (arr.at(8).as_array_size() == 0));
    assert(arr.at(9).is_object() && (arr.at(9).as_object_size() == 0));

    const auto& sub = obj.at(&"object").as_object();
    assert(sub.size() == 3);
    assert(sub.at(&"dollar").is_string() && (sub.at(&"dollar").as_string() == "$"));
    assert(sub.at(&"slashes").is_string() && (sub.at(&"slashes").as_string() == "a/b"));

    const auto& xarr = sub.at(&"nested").as_object().at(&"x").as_array();
    assert(xarr.size() == 3);
    assert(xarr.at(0).is_number() && (xarr.at(0).as_number() == 1));
    assert(xarr.at(1).is_number() && (xarr.at(1).as_number() == 2));
    assert(xarr.at(2).is_number() && (xarr.at(2).as_number() == 3));

    // Formatting in JSON mode yields ASCII-only strict JSON, which must parse
    // back to the same values.
    ::asteria::cow_string out = val.to_string(::taxon::option_json_mode);
    assert(out.size() != 0);
    assert(out.c_str()[0] == '{');
    assert(out.c_str()[out.size() - 1] == '}');
    for(::std::size_t i = 0; i < out.size(); ++i) {
      unsigned char c = static_cast<unsigned char>(out.c_str()[i]);
      assert((c >= 0x20) && (c <= 0x7E));
    }

    ::taxon::Value val2;
    assert(val2.parse(out, ::taxon::option_json_mode));
    assert(val2.is_object() && (val2.as_object_size() == 17));
    assert(val2.as_object().at(&"unicode").as_string() == "猫😂");
    assert(val2.as_object().at(&"subnormal").as_number()
           == ::std::numeric_limits<double>::denorm_min());
    assert(val2.as_object().at(&"array").as_array_size() == 10);
    assert(val2.as_object().at(&"object").as_object().at(&"slashes").as_string() == "a/b");

    // Normalization of strict JSON tokens.
    static constexpr char compact[] = R"([null,true,false,0,-0.5,1e2,"hi",[1,2],{"k":"v"}])";
    assert(val2.parse(compact, ::taxon::option_json_mode));
    assert(val2.to_string(::taxon::option_json_mode)
           == R"([null,true,false,0,-0.5,100,"hi",[1,2],{"k":"v"}])");

    assert(val2.parse(&R"("a\/b\u732B")", ::taxon::option_json_mode));
    assert(val2.to_string(::taxon::option_json_mode) == R"("a\/b\u732B")");
  }
