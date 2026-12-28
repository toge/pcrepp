#include "catch2/catch_all.hpp"
#include "pcrepp.hpp"
#include "pcrepp_glaze.hpp"

#include <string>
#include <string_view>

using namespace std::string_view_literals;

struct Person {
  std::string_view name;
  int age;
  std::string_view email;
  double score;
};

template <>
struct glz::meta<Person> {
  using type = Person;
  static constexpr auto value = glz::object(
    "name", &Person::name,
    "age", &Person::age,
    "email", &Person::email,
    "score", &Person::score
  );
};

struct Partial {
  std::string_view name;
  int age;
};

template <>
struct glz::meta<Partial> {
  using type = Partial;
  static constexpr auto value = glz::object(
    "name", &Partial::name,
    "age", &Partial::age
  );
};

struct ExtraField {
  std::string_view name;
  int age;
  std::string_view extra;
};

template <>
struct glz::meta<ExtraField> {
  using type = ExtraField;
  static constexpr auto value = glz::object(
    "name", &ExtraField::name,
    "age", &ExtraField::age,
    "extra", &ExtraField::extra
  );
};

struct WithBool {
  std::string_view name;
  bool active;
};

template <>
struct glz::meta<WithBool> {
  using type = WithBool;
  static constexpr auto value = glz::object(
    "name", &WithBool::name,
    "active", &WithBool::active
  );
};

struct WithDefaults {
  std::string_view name;
  int port    = 8080;
  bool active = true;
};

template <>
struct glz::meta<WithDefaults> {
  using type = WithDefaults;
  static constexpr auto value = glz::object(
    "name", &WithDefaults::name,
    "port", &WithDefaults::port,
    "active", &WithDefaults::active
  );
};

struct WithStringDefaults {
  std::string_view name = "fallback";
  int count             = 7;
};

template <>
struct glz::meta<WithStringDefaults> {
  using type = WithStringDefaults;
  static constexpr auto value = glz::object(
    "name", &WithStringDefaults::name,
    "count", &WithStringDefaults::count
  );
};

TEST_CASE("Glaze integration: extract_as from match_result", "[glaze]") {
  auto ctx_res = pcrepp::context<>::create(
    R"((?<name>\w+) age (?<age>\d+) email (?<email>\S+) score (?<score>[\d.]+))"
  );
  REQUIRE(ctx_res.has_value());
  auto const& ctx = *ctx_res;

  SECTION("All fields match via extract_as") {
    auto mr = ctx.find("John age 30 email john@example.com score 85.5");
    REQUIRE(mr.has_value());

    auto person = pcrepp::extract_as<Person>(*mr);
    REQUIRE(person.has_value());
    CHECK(person->name == "John");
    CHECK(person->age == 30);
    CHECK(person->email == "john@example.com");
    CHECK(person->score == 85.5);
  }

  SECTION("No match returns unexpected") {
    auto mr = ctx.find("nothing matches");
    REQUIRE(mr.has_value());

    auto person = pcrepp::extract_as<Person>(*mr);
    REQUIRE_FALSE(person.has_value());
    CHECK(person.error().find("no match") != std::string_view::npos);
  }

  SECTION("error_on_missing_keys: struct field not in regex") {
    auto ctx2_res = pcrepp::context<>::create(R"((?<name>\w+))");
    REQUIRE(ctx2_res.has_value());
    auto const& ctx2 = *ctx2_res;

    auto mr = ctx2.find("John");
    REQUIRE(mr.has_value());

    auto partial = pcrepp::extract_as<Partial, glz::opts{.error_on_missing_keys = true}>(*mr);
    REQUIRE_FALSE(partial.has_value());
    CHECK(partial.error().find("age") != std::string_view::npos);
  }

  SECTION("error_on_unknown_keys: named capture not in struct") {
    auto ctx2_res = pcrepp::context<>::create(
      R"((?<name>\w+) age (?<age>\d+) email (?<email>\S+))"
    );
    REQUIRE(ctx2_res.has_value());
    auto const& ctx2 = *ctx2_res;

    auto mr = ctx2.find("John age 30 email john@example.com");
    REQUIRE(mr.has_value());

    auto partial = pcrepp::extract_as<Partial, glz::opts{.error_on_unknown_keys = true}>(*mr);
    REQUIRE_FALSE(partial.has_value());
    CHECK(partial.error().find("email") != std::string_view::npos);
  }

  SECTION("Missing capture silently leaves default with default opts") {
    auto ctx2_res = pcrepp::context<>::create(R"((?<name>\w+))");
    REQUIRE(ctx2_res.has_value());
    auto const& ctx2 = *ctx2_res;

    auto mr = ctx2.find("John");
    REQUIRE(mr.has_value());

    auto extra = pcrepp::extract_as<ExtraField>(*mr);
    REQUIRE(extra.has_value());
    CHECK(extra->name == "John");
    CHECK(extra->age == 0);  // default
    CHECK(extra->extra.empty());  // default
  }
}

TEST_CASE("Glaze integration: bool field", "[glaze]") {
  auto ctx_res = pcrepp::context<>::create(
    R"((?<name>\w+) active (?<active>\w+))"
  );
  REQUIRE(ctx_res.has_value());
  auto const& ctx = *ctx_res;

  SECTION("Bool 'true'") {
    auto mr = ctx.find("John active true");
    REQUIRE(mr.has_value());

    auto r = pcrepp::extract_as<WithBool>(*mr);
    REQUIRE(r.has_value());
    CHECK(r->name == "John");
    CHECK(r->active == true);
  }

  SECTION("Bool '1'") {
    auto mr = ctx.find("John active 1");
    REQUIRE(mr.has_value());

    auto r = pcrepp::extract_as<WithBool>(*mr);
    REQUIRE(r.has_value());
    CHECK(r->active == true);
  }

  SECTION("Bool 'false'") {
    auto mr = ctx.find("John active false");
    REQUIRE(mr.has_value());

    auto r = pcrepp::extract_as<WithBool>(*mr);
    REQUIRE(r.has_value());
    CHECK(r->active == false);
  }

  SECTION("Bool '0'") {
    auto mr = ctx.find("John active 0");
    REQUIRE(mr.has_value());

    auto r = pcrepp::extract_as<WithBool>(*mr);
    REQUIRE(r.has_value());
    CHECK(r->active == false);
  }

  SECTION("Bool invalid value returns unexpected") {
    auto mr = ctx.find("John active maybe");
    REQUIRE(mr.has_value());

    auto r = pcrepp::extract_as<WithBool>(*mr);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().find("active") != std::string_view::npos);
  }
}

TEST_CASE("Glaze integration: unmatched optional captures keep struct defaults", "[glaze]") {
  auto ctx_res = pcrepp::context<>::create(R"((?<name>\w+)(?: port (?<port>\d+))?(?: active (?<active>\w+))?)");
  REQUIRE(ctx_res.has_value());
  auto const& ctx = *ctx_res;

  SECTION("default opts keeps struct default values") {
    auto mr = ctx.find("John");
    REQUIRE(mr.has_value());

    auto r = pcrepp::extract_as<WithDefaults>(*mr);
    REQUIRE(r.has_value());
    CHECK(r->name == "John");
    CHECK(r->port == 8080);
    CHECK(r->active == true);
  }

  SECTION("error_on_missing_keys reports unmatched optional capture") {
    auto mr = ctx.find("John");
    REQUIRE(mr.has_value());

    auto r = pcrepp::extract_as<WithDefaults, glz::opts{.error_on_missing_keys = true}>(*mr);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().find("port") != std::string_view::npos);
  }
}

TEST_CASE("Glaze integration: empty match and unset capture are distinguished", "[glaze]") {
  auto ctx_res = pcrepp::context<>::create(R"((?<name>\w*)(?: count (?<count>\d*))?)");
  REQUIRE(ctx_res.has_value());
  auto mr = ctx_res->find("");
  REQUIRE(mr.has_value());
  REQUIRE(static_cast<bool>(*mr));

  auto r = pcrepp::extract_as<WithStringDefaults>(*mr);
  REQUIRE(r.has_value());
  CHECK(r->name.empty());  // matched empty string overwrites the default
  CHECK(r->count == 7);    // unset optional keeps the default
}

TEST_CASE("Glaze integration: find_all_as propagates parse failures", "[glaze][nttp]") {
  auto const r = pcrepp::find_all_as<"(?<name>\\w+) age (?<age>\\w+)", Partial>("Alice age 25, Bob age bad");
  REQUIRE_FALSE(r.has_value());
  CHECK(r.error().find("age") != std::string_view::npos);
}

TEST_CASE("Glaze integration: numeric parse failures return unexpected", "[glaze]") {
  SECTION("integer parse failure") {
    auto ctx_res = pcrepp::context<>::create(R"((?<name>\w+) age (?<age>\w+))");
    REQUIRE(ctx_res.has_value());
    auto mr = ctx_res->find("John age abc");
    REQUIRE(mr.has_value());

    auto r = pcrepp::extract_as<Partial>(*mr);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().find("age") != std::string_view::npos);
  }

  SECTION("floating-point parse failure") {
    auto ctx_res = pcrepp::context<>::create(R"((?<name>\w+) age (?<age>\d+) email (?<email>\S+) score (?<score>\S+))");
    REQUIRE(ctx_res.has_value());
    auto mr = ctx_res->find("John age 30 email john@example.com score abc");
    REQUIRE(mr.has_value());

    auto r = pcrepp::extract_as<Person>(*mr);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().find("score") != std::string_view::npos);
  }
}

TEST_CASE("Glaze integration: find_as with context", "[glaze]") {
  auto ctx_res = pcrepp::context<>::create(
    R"((?<name>\w+) age (?<age>\d+))"
  );
  REQUIRE(ctx_res.has_value());
  auto const& ctx = *ctx_res;

  SECTION("Basic find_as") {
    auto person = pcrepp::find_as<Partial>(ctx, "Alice age 25");
    REQUIRE(person.has_value());
    CHECK(person->name == "Alice");
    CHECK(person->age == 25);
  }

  SECTION("find_as with no match returns unexpected") {
    auto person = pcrepp::find_as<Partial>(ctx, "???");
    REQUIRE_FALSE(person.has_value());
    CHECK(person.error().find("no match") != std::string_view::npos);
  }
}

TEST_CASE("Glaze integration: NTTP find_as", "[glaze][nttp]") {
  SECTION("Basic NTTP find_as") {
    auto person = pcrepp::find_as<"(?<name>\\w+) age (?<age>\\d+)", Partial>(
      "Bob age 35"
    );
    REQUIRE(person.has_value());
    CHECK(person->name == "Bob");
    CHECK(person->age == 35);
  }

  SECTION("NTTP find_as with no match") {
    auto person = pcrepp::find_as<"(?<name>\\w+) age (?<age>\\d+)", Partial>(
      "no match here"
    );
    REQUIRE_FALSE(person.has_value());
    CHECK(person.error().find("no match") != std::string_view::npos);
  }

  SECTION("NTTP find_as with no-JIT") {
    auto person = pcrepp::find_as<"(?<name>\\w+) age (?<age>\\d+)", Partial, glz::opts{}, false>(
      "Charlie age 40"
    );
    REQUIRE(person.has_value());
    CHECK(person->name == "Charlie");
    CHECK(person->age == 40);
  }
}

TEST_CASE("Glaze integration: NTTP find_all_as", "[glaze][nttp]") {
  SECTION("Basic find_all_as") {
    auto people = pcrepp::find_all_as<"(?<name>\\w+) age (?<age>\\d+)", Partial>(
      "Alice age 25, Bob age 35, Charlie age 40"
    );
    REQUIRE(people.has_value());
    REQUIRE(people->size() == 3);
    CHECK((*people)[0].name == "Alice");
    CHECK((*people)[0].age == 25);
    CHECK((*people)[1].name == "Bob");
    CHECK((*people)[1].age == 35);
    CHECK((*people)[2].name == "Charlie");
    CHECK((*people)[2].age == 40);
  }

  SECTION("find_all_as with no match returns empty vector") {
    auto people = pcrepp::find_all_as<"(?<name>\\w+) age (?<age>\\d+)", Partial>(
      "no matches here"
    );
    REQUIRE(people.has_value());
    CHECK(people->empty());
  }

  SECTION("find_all_as returns unexpected on late match limit error") {
    using strict_ctx = pcrepp::context<false, PCRE2_JIT_COMPLETE | PCRE2_JIT_PARTIAL_SOFT>;
    auto ctx_res = strict_ctx::create(R"(z|(?<name>x+) age (?<age>\d+))");
    REQUIRE(ctx_res.has_value());
    auto& ctx = *ctx_res;
    ctx.set_match_limit(10u);

    auto const input  = "z " + std::string(24uz, 'x');
    auto const direct = pcrepp::find_as<Partial>(ctx, input);
    REQUIRE(direct.has_value());
    CHECK(direct->name.empty());
    CHECK(direct->age == 0);

    auto people = pcrepp::find_all_as<R"((*LIMIT_MATCH=10)z|(?<name>(x+x+)+)y)", Partial, glz::opts{}, false>(input);
    REQUIRE_FALSE(people.has_value());
    CHECK(people.error().find("code " + std::to_string(PCRE2_ERROR_MATCHLIMIT)) != std::string_view::npos);
  }
}

TEST_CASE("Glaze integration: NTTP find_as with explicit JITFlags", "[glaze][nttp]") {
  SECTION("find_as accepts explicit JITFlags") {
    auto const person = pcrepp::find_as<R"((?<name>\w+) age (?<age>\d+))", Partial, glz::opts{}, true, PCRE2_JIT_PARTIAL_SOFT>("Eve age 22");
    REQUIRE(person.has_value());
    CHECK(person->name == "Eve");
    CHECK(person->age == 22);
  }

  SECTION("find_all_as accepts explicit JITFlags") {
    auto const people = pcrepp::find_all_as<R"((?<name>\w+) age (?<age>\d+))", Partial, glz::opts{}, true, PCRE2_JIT_PARTIAL_SOFT>("Eve age 22, Bob age 35");
    REQUIRE(people.has_value());
    REQUIRE(people->size() == 2);
    CHECK((*people)[0].name == "Eve");
    CHECK((*people)[1].name == "Bob");
  }

  SECTION("compile error propagates through shared context cache") {
    auto const r = pcrepp::find_as<"(", Partial>("x");
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().find("Compile error") != std::string::npos);
  }
}

TEST_CASE("Glaze integration: error handling with NTTP", "[glaze][nttp]") {
  SECTION("error_on_missing_keys with NTTP") {
    // Pattern has only name, but ExtraField wants name+age+extra
    auto result = pcrepp::find_as<"(?<name>\\w+)", ExtraField, glz::opts{.error_on_missing_keys = true}>(
      "John"
    );
    REQUIRE_FALSE(result.has_value());
  }

  SECTION("error_on_unknown_keys with NTTP") {
    // Pattern has name+age+email, but Partial only has name+age
    auto result = pcrepp::find_as<
      "(?<name>\\w+) age (?<age>\\d+) email (?<email>\\S+)",
      Partial,
      glz::opts{.error_on_unknown_keys = true}
    >("John age 30 email john@example.com");
    REQUIRE_FALSE(result.has_value());
  }
}

TEST_CASE("Glaze integration: error_on_unknown_keys reporting and zero-allocation scan", "[glaze]") {
  SECTION("reports the first unknown capture in name table order") {
    auto const r = pcrepp::find_as<
      "(?<name>\\w+) (?<age>\\d+) (?<zeta>\\w+) (?<alpha>\\w+)",
      Partial,
      glz::opts{.error_on_unknown_keys = true}
    >("John 30 z a");
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error() == "unknown named capture: alpha");
  }

  SECTION("succeeds when all named captures match fields") {
    auto const r = pcrepp::find_as<
      "(?<name>\\w+) age (?<age>\\d+)",
      Partial,
      glz::opts{.error_on_unknown_keys = true}
    >("John age 30");
    REQUIRE(r.has_value());
    CHECK(r->name == "John");
    CHECK(r->age == 30);
  }

  SECTION("succeeds when the pattern has no named captures") {
    auto const r = pcrepp::find_as<"x", Partial, glz::opts{.error_on_unknown_keys = true}>("x");
    REQUIRE(r.has_value());
    CHECK(r->name.empty());
    CHECK(r->age == 0);
  }

  SECTION("handles varying name lengths and padding stride") {
    // age (i=0), name (i=1) の既知キーを stride で通過した後、長い未知キーを検出する
    auto const r1 = pcrepp::find_as<
      "(?<age>\\d+)-(?<name>\\w+)-(?<z_longername>\\w+)",
      Partial,
      glz::opts{.error_on_unknown_keys = true}
    >("30-John-abc");
    REQUIRE_FALSE(r1.has_value());
    CHECK(r1.error() == "unknown named capture: z_longername");

    // 既知キー通過後、短い未知キー x (1 文字 + パディング) の NUL 終端を検出する
    auto const r2 = pcrepp::find_as<
      "(?<age>\\d+)-(?<name>\\w+)-(?<x>\\w+)-(?<z_longername>\\w+)",
      Partial,
      glz::opts{.error_on_unknown_keys = true}
    >("30-John-abc-def");
    REQUIRE_FALSE(r2.has_value());
    CHECK(r2.error() == "unknown named capture: x");
  }
}
