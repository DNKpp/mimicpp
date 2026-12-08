//          Copyright Dominic (DNKpp) Koepke 2024-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include "mimic++/printing/StatePrinter.hpp"
#include "mimic++/printing/state/C++23Backports.hpp"
#include "mimic++/printing/state/CommonTypes.hpp"

#include <array>
#include <filesystem>
#include <memory>
#include <ranges>
#include <span>

using namespace mimicpp;

namespace
{
    using StringPrintIterator = std::string::iterator;
    using WStringPrintIterator = std::wstring::iterator;

    class NonPrinter
    {
    };

    class CustomIntPrinter
    {
    public:
        template <typename OutIter>
        static OutIter print(OutIter out, [[maybe_unused]] int& value)
        {
            return out;
        }
    };

    class CustomConstIntPrinter
    {
    public:
        template <typename OutIter>
        static OutIter print(OutIter out, [[maybe_unused]] const int& value)
        {
            return out;
        }
    };
}

TEMPLATE_TEST_CASE_SIG(
    "printer_for determines whether the given type satisfies the requirements.",
    "[print]",
    ((bool expected, typename Printer, typename OutIter, typename T), expected, Printer, OutIter, T),
    (false, NonPrinter, StringPrintIterator, int),
    (false, NonPrinter, WStringPrintIterator, int),

    (false, CustomIntPrinter, StringPrintIterator, const float),
    (false, CustomIntPrinter, WStringPrintIterator, const float),
    (true, CustomIntPrinter, StringPrintIterator, int),
    (true, CustomIntPrinter, WStringPrintIterator, int),
    (false, CustomIntPrinter, StringPrintIterator, const int),
    (false, CustomIntPrinter, WStringPrintIterator, const int),

    (false, CustomConstIntPrinter, StringPrintIterator, const std::string),
    (false, CustomConstIntPrinter, WStringPrintIterator, const std::wstring),
    (true, CustomConstIntPrinter, StringPrintIterator, int),
    (true, CustomConstIntPrinter, WStringPrintIterator, int),
    (true, CustomConstIntPrinter, StringPrintIterator, const int),
    (true, CustomConstIntPrinter, WStringPrintIterator, const int))
{
    STATIC_REQUIRE(expected == printer_for<Printer, OutIter, T>);
}

namespace
{
    class NonPrintable
    {
    };

    class CustomPrintable
    {
    };

    class InternalPrintable
    {
    };

    class CustomAndInternalPrintable
    {
    };

    class FormatPrintable
    {
    };

    class FormatAndCustomPrintable
    {
    };
}

template <>
class custom::Printer<CustomPrintable>
{
public:
    inline static int printCallCounter{0};

    static auto print(print_iterator auto out, CustomPrintable const&)
    {
        ++printCallCounter;
        return format::format_to(out, "CustomPrintable");
    }
};

template <>
struct printing::detail::state::common_type_printer<InternalPrintable>
{
    inline static int printCallCounter{0};

    static auto print(print_iterator auto out, InternalPrintable const&)
    {
        ++printCallCounter;
        return format::format_to(out, "InternalPrintable");
    }
};

template <>
class custom::Printer<CustomAndInternalPrintable>
{
public:
    inline static int printCallCounter{0};

    static auto print(print_iterator auto out, CustomAndInternalPrintable const&)
    {
        ++printCallCounter;
        return format::format_to(out, "CustomAndInternalPrintable - custom::Printer");
    }
};

template <>
struct printing::detail::state::common_type_printer<CustomAndInternalPrintable>
{
    inline static int printCallCounter{0};

    static auto print(print_iterator auto out, CustomAndInternalPrintable const&)
    {
        ++printCallCounter;
        return format::format_to(out, "CustomAndInternalPrintable - detail::Printer");
    }
};

template <typename Char>
struct format::formatter<FormatPrintable, Char>
{
    inline static int printCallCounter{0};

    static constexpr auto parse(auto& ctx)
    {
        return ctx.begin();
    }

    static auto format(FormatPrintable const&, auto& ctx)
    {
        ++printCallCounter;
        return format::format_to(ctx.out(), "FormatPrintable");
    }
};

template <>
class custom::Printer<FormatAndCustomPrintable>
{
public:
    inline static int printCallCounter{0};

    static auto print(print_iterator auto out, FormatAndCustomPrintable const&)
    {
        ++printCallCounter;
        return format::format_to(out, "FormatAndCustomPrintable");
    }
};

template <typename Char>
struct format::formatter<FormatAndCustomPrintable, Char>
{
    inline static int printCallCounter{0};

    static constexpr auto parse(auto& ctx)
    {
        return ctx.begin();
    }

    static auto format(FormatAndCustomPrintable const&, auto& ctx)
    {
        ++printCallCounter;
        return format::format_to(ctx.out(), "FormatAndCustomPrintable");
    }
};

TEST_CASE(
    "print selects the best option to print a given value.",
    "[print]")
{
    std::basic_stringstream<CharT> stream{};

    SECTION("custom::Printer specialization is supported.")
    {
        using Printer = custom::Printer<CustomPrintable>;
        Printer::printCallCounter = 0;

        constexpr CustomPrintable value{};

        print(std::ostreambuf_iterator{stream}, value);
        REQUIRE(Printer::printCallCounter == 1);

        CHECK_THAT(
            std::move(stream).str(),
            Catch::Matchers::Equals("CustomPrintable"));
    }

    SECTION("internal Printer specializations are supported.")
    {
        using Printer = printing::detail::state::common_type_printer<InternalPrintable>;
        Printer::printCallCounter = 0;

        constexpr InternalPrintable value{};

        print(std::ostreambuf_iterator{stream}, value);
        REQUIRE(Printer::printCallCounter == 1);

        CHECK_THAT(
            std::move(stream).str(),
            Catch::Matchers::Equals("InternalPrintable"));
    }

    SECTION("custom::Printer is preferred, if both printers have valid specializations.")
    {
        using CustomPrinter = custom::Printer<CustomAndInternalPrintable>;
        using DetailPrinter = printing::detail::state::common_type_printer<CustomAndInternalPrintable>;
        CustomPrinter::printCallCounter = 0;
        DetailPrinter::printCallCounter = 0;

        constexpr CustomAndInternalPrintable value{};

        print(std::ostreambuf_iterator{stream}, value);
        REQUIRE(CustomPrinter::printCallCounter == 1);
        REQUIRE(DetailPrinter::printCallCounter == 0);

        CHECK_THAT(
            stream.str(),
            Catch::Matchers::Equals("CustomAndInternalPrintable - custom::Printer"));
    }

    SECTION("format::formatter specialization is supported.")
    {
        using Printer = format::formatter<FormatPrintable, CharT>;
        Printer::printCallCounter = 0;

        constexpr FormatPrintable value{};

        print(std::ostreambuf_iterator{stream}, value);
        REQUIRE(Printer::printCallCounter == 1);
        CHECK_THAT(
            std::move(stream).str(),
            Catch::Matchers::Equals("FormatPrintable"));
    }

    SECTION("custom::Printer specialization is preferred.")
    {
        using Printer = custom::Printer<FormatAndCustomPrintable>;
        Printer::printCallCounter = 0;

        constexpr FormatAndCustomPrintable value{};

        print(std::ostreambuf_iterator{stream}, value);
        REQUIRE(Printer::printCallCounter == 1);
        CHECK_THAT(
            std::move(stream).str(),
            Catch::Matchers::Equals("FormatAndCustomPrintable"));
    }

    SECTION("Strings have special treatment.")
    {
        SECTION("Empty strings are supported.")
        {
            std::string const str{};

            print(std::ostreambuf_iterator{stream}, str);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals("\"\""));
        }

        SECTION("Strings with arbitrary size are supported.")
        {
            std::string const str{"Hello, World!"};

            print(std::ostreambuf_iterator{stream}, str);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals("\"Hello, World!\""));
        }

        SECTION("Raw string literals are supported.")
        {
            print(std::ostreambuf_iterator{stream}, "Hello, World!");
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals("\"Hello, World!\""));
        }

        SECTION("std::string_views are supported.")
        {
            print(std::ostreambuf_iterator{stream}, StringViewT{"Hello, World!"});
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals("\"Hello, World!\""));
        }
    }

#ifdef __cpp_lib_source_location
    SECTION("std::source_location has specialized printer.")
    {
        constexpr std::source_location loc = std::source_location::current();

        CHECK_THAT(
            mimicpp::print(loc),
            Catch::Matchers::Matches(
                // should be close enough to what is allowed on all systems
                R"(`((\d|\w|_|-|\+|\*)+(\\|/)){2})"
                R"(StatePrinter\.cpp)"
                R"(:\d+`, `.+`)"));
    }
#endif

    SECTION("std::optional and std::nullopt_t have special treatment")
    {
        CHECK_THAT(
            mimicpp::print(std::nullopt),
            Catch::Matchers::Equals("nullopt"));
        CHECK_THAT(
            mimicpp::print(std::optional<int>{}),
            Catch::Matchers::Equals("nullopt"));
        CHECK_THAT(
            mimicpp::print(std::optional<NonPrintable>{}),
            Catch::Matchers::Equals("nullopt"));
        CHECK_THAT(
            mimicpp::print(std::optional{1337}),
            Catch::Matchers::Equals("1337"));
        CHECK_THAT(
            mimicpp::print(std::optional{NonPrintable{}}),
            Catch::Matchers::Equals("{?}"));
    }

    SECTION("std::variant has special treatment.")
    {
        CHECK_THAT(
            mimicpp::print(std::variant<std::monostate, int>{}),
            Catch::Matchers::Equals("(monostate)"));
        CHECK_THAT(
            mimicpp::print(std::variant<std::monostate, int>{42}),
            Catch::Matchers::Equals("(42)"));
        CHECK_THAT(
            mimicpp::print(std::variant<NonPrintable>{}),
            Catch::Matchers::Equals("({?})"));

        SECTION("valueless_by_exception is gracefully handled.")
        {
            struct Test
            {
                Test() = default;

                Test(const Test&)
                {
                    throw std::runtime_error("copy ctor");
                }

                Test& operator=(const Test&) = default;
            };

            std::variant<std::monostate, Test> variant{};

            try
            {
                variant = Test{};
            }
            catch ([[maybe_unused]] std::runtime_error const& ex)
            {
            }
            REQUIRE(variant.valueless_by_exception());

            CHECK_THAT(
                mimicpp::print(variant),
                Catch::Matchers::Equals("()"));
        }
    }

    SECTION("When nothing matches, a default token is inserted.")
    {
        constexpr NonPrintable value{};
        print(std::ostreambuf_iterator{stream}, value);
        CHECK_THAT(
            std::move(stream).str(),
            Catch::Matchers::Equals("{?}"));
    }
}

TEST_CASE(
    "All forward-ranges are printable.",
    "[print]")
{
    StringStreamT stream{};

    SECTION("Empty ranges are supported.")
    {
        std::vector<int> const vec{};

        StringT const expected{"[]"};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, vec);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                print(vec),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("Ranges with single element are supported.")
    {
        std::vector const vec{42};

        StringT const expected{"[42]"};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, vec);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                print(vec),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("Ranges with multiple elements are supported.")
    {
        std::vector const vec{42, 1337};

        StringT const expected{"[42, 1337]"};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, vec);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                print(vec),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("Range elements are forwarded to the print function..")
    {
        const std::vector vec{NonPrintable{}, NonPrintable{}, NonPrintable{}};

        StringT const expected{"[{?}, {?}, {?}]"};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, vec);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                print(vec),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("All std views are supported.")
    {
        std::vector const vec{42, 1337};

        // mutable func removes const begin/end overloads from transform_view
        auto func = [](const auto v) mutable { return 2 * v; };

        StringT const expected{"[84, 2674]"};

        SECTION("Printing to specific out-iter.")
        {
            print(
                std::ostreambuf_iterator{stream},
                vec | std::views::transform(func));
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                print(vec | std::views::transform(func)),
                Catch::Matchers::Equals(expected));
        }
    }
}

namespace test
{
    template <typename... Ts>
    struct CustomTuple
    {
        std::tuple<Ts...> inner{};
    };

    template <std::size_t index, typename... Ts>
    [[nodiscard]]
    constexpr decltype(auto) get(CustomTuple<Ts...> const& tuple)
    {
        return std::get<index>(tuple.inner);
    }
}

template <typename... Ts>
struct std::tuple_size<test::CustomTuple<Ts...>>
    : public std::integral_constant<std::size_t, sizeof...(Ts)>
{
};

template <std::size_t index, typename... Ts>
struct std::tuple_element<index, test::CustomTuple<Ts...>>
    : public std::tuple_element<index, std::tuple<Ts...>>
{
};

TEST_CASE(
    "All tuple-like types are printable.",
    "[print]")
{
    StringStreamT stream{};

    SECTION("Empty tuples.")
    {
        StringT const expected{"()"};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, std::tuple{});
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                mimicpp::print(std::tuple{}),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("Tuples with printable elements.")
    {
        StringT const expected{"(1337)"};

        constexpr std::tuple tuple{1337};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, tuple);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                mimicpp::print(tuple),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("Tuples with mixed elements.")
    {
        StringT const expected{"({?}, 1337)"};

        constexpr std::tuple tuple{NonPrintable{}, 1337};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, tuple);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                mimicpp::print(tuple),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("Tuples with view element.")
    {
        StringT const expected{"([42, 1337])"};

        // mutable func removes const begin/end overloads from transform_view
        auto func = [](auto const v) mutable { return v; };
        std::vector const vec{42, 1337};
        std::tuple tuple{vec | std::views::transform(func)};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, tuple);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                mimicpp::print(tuple),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("Pairs with printable elements.")
    {
        StringT const expected{"(1337, 42)"};

        constexpr std::pair pair{1337, 42};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, pair);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                mimicpp::print(pair),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("Custom tuple-likes are supported.")
    {
        StringT const expected{"(1337, 42)"};

        constexpr test::CustomTuple<int, float> tuple{
            .inner{1337, 42.f}
        };

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, tuple);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                mimicpp::print(tuple),
                Catch::Matchers::Equals(expected));
        }
    }
}

TEST_CASE(
    "Types which are both a forward-range and tuple-like are printed as a range, "
    "without triggering an ambiguous printer selection.",
    "[print]")
{
    // see: https://github.com/DNKpp/mimicpp/issues/176
    // std::ranges::subrange (and similarly std::array and std::span) models both `std::ranges::forward_range`
    // and the internal `tuple_like` concept at the same time.
    // Without properly disambiguating `cxx23_backport_printer`, the compiler would report an
    // ambiguous partial specialization, because both the range- and the tuple-like-specialization
    // would be equally viable.

    StringStreamT stream{};

    SECTION("std::ranges::subrange is printed as a range.")
    {
        std::vector const vec{42, 1337, 421'337};
        std::ranges::subrange const subrange{vec};

        StringT const expected{"[42, 1337, 421337]"};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, subrange);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                print(subrange),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("An empty std::ranges::subrange is printed as a range.")
    {
        std::vector<int> const vec{};
        std::ranges::subrange const subrange{vec};

        StringT const expected{"[]"};

        CHECK_THAT(
            print(subrange),
            Catch::Matchers::Equals(expected));
    }

    SECTION("std::array is also both a forward-range and tuple-like, and is printed as a range.")
    {
        std::array const arr{42, 1337};

        StringT const expected{"[42, 1337]"};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, arr);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                print(arr),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("A fixed-extent std::span is also both a forward-range and tuple-like, and is printed as a range.")
    {
        std::array const backing{42, 1337};
        std::span<int const, 2> const span{backing};

        StringT const expected{"[42, 1337]"};

        SECTION("Printing to specific out-iter.")
        {
            print(std::ostreambuf_iterator{stream}, span);
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals(expected));
        }

        SECTION("Printing to string")
        {
            CHECK_THAT(
                print(span),
                Catch::Matchers::Equals(expected));
        }
    }

    SECTION("A dynamic-extent std::span is only a range (not tuple-like) and is printed as such.")
    {
        std::vector const vec{42, 1337};
        std::span<int const> const span{vec};

        StringT const expected{"[42, 1337]"};

        CHECK_THAT(
            print(span),
            Catch::Matchers::Equals(expected));
    }
}

TEST_CASE(
    "Pointer-likes are printed in hex-format."
    "[print]")
{
    SECTION("Explicit nullptr.")
    {
        CHECK_THAT(
            mimicpp::print(nullptr),
            Catch::Matchers::Matches("nullptr"));
    }

    SECTION("Raw pointers.")
    {
        CHECK_THAT(
            mimicpp::print(reinterpret_cast<void const*>(std::uintptr_t{})),
            Catch::Matchers::Matches("nullptr"));

        CHECK_THAT(
            mimicpp::print(reinterpret_cast<char const*>(std::uintptr_t{0x1234u})),
            Catch::Matchers::Matches("0x0{1,12}1234"));
        CHECK_THAT(
            mimicpp::print(reinterpret_cast<std::string const*>(std::uintptr_t{0x1234u})),
            Catch::Matchers::Matches("0x0{1,12}1234"));

#if not MIMICPP_DETAIL_IS_32BIT
        CHECK_THAT(
            mimicpp::print(reinterpret_cast<void const*>(std::uintptr_t{0x1234'5678'90AB'CDEFu})),
            Catch::Matchers::Matches("0x1234567890[Aa][Bb][Cc][Dd][Ee][Ff]"));
#else
        REQUIRE_THAT(
            mimicpp::print(reinterpret_cast<const void*>(std::uintptr_t{0x90AB'CDEFu})),
            Catch::Matchers::Matches("0x90[Aa][Bb][Cc][Dd][Ee][Ff]"));
#endif
    }

    SECTION("Function pointers.")
    {
        void (*fun)(int) = [](int) {};

        std::string const regex =
            R"(0x[\dA-Fa-f])"
#if not MIMICPP_DETAIL_IS_32BIT
            "{16}";
#else
            "{8}";
#endif
        CHECK_THAT(print(fun), Catch::Matchers::Matches(regex));
        CHECK_THAT(
            print(decltype(fun){}),
            Catch::Matchers::Matches("nullptr"));
    }

    SECTION("Member pointers.")
    {
        struct MyObject
        {
            int x{};

            void foo()
            {
            }
        };

        CHECK_THAT(print(&MyObject::x), Catch::Matchers::Matches(R"(0x[\dA-Fa-f]{4,24})"));
        using MemberDataPtr = decltype(&MyObject::x);
        CHECK_THAT(
            print(MemberDataPtr{}),
            Catch::Matchers::Matches("nullptr"));

        CHECK_THAT(print(&MyObject::foo), Catch::Matchers::Matches(R"(0x[\dA-Fa-f]{8,48})"));
        using MemberFunPtr = decltype(&MyObject::foo);
        CHECK_THAT(
            print(MemberFunPtr{}),
            Catch::Matchers::Matches("nullptr"));
    }

    SECTION("Std smart-pointers are unwrapped.")
    {
        CHECK_THAT(
            mimicpp::print(std::unique_ptr<int>{}),
            Catch::Matchers::Matches("nullptr"));

        auto const uniqueInt = std::make_unique<int>(42);
        CHECK_THAT(
            mimicpp::print(uniqueInt),
            Catch::Matchers::Matches(print(uniqueInt.get())));

        CHECK_THAT(
            mimicpp::print(std::shared_ptr<int>{}),
            Catch::Matchers::Matches("nullptr"));
        auto sharedInt = std::make_shared<int>(42);
        CHECK_THAT(
            mimicpp::print(sharedInt),
            Catch::Matchers::Matches(print(sharedInt.get())));

        std::weak_ptr<int> weak{};
        CHECK_THAT(
            mimicpp::print(weak),
            Catch::Matchers::Matches("nullptr"));
        weak = sharedInt;
        CHECK_THAT(
            mimicpp::print(weak),
            Catch::Matchers::Matches(print(sharedInt.get())));
        sharedInt.reset();
        CHECK_THAT(
            mimicpp::print(weak),
            Catch::Matchers::Matches("expired"));
    }
}

namespace
{
    struct my_char
    {
        char c{};

        bool operator==(my_char const&) const = default;
    };

    class MyString
    {
    public:
        std::vector<my_char> inner{};
    };

    class MyNonPrintableString
    {
    public:
        std::string inner{};
    };
}

template <>
struct mimicpp::is_character<my_char>
    : public std::true_type
{
};

template <>
class custom::Printer<my_char>
{
public:
    static auto print(auto outIter, my_char const myChar)
    {
        return mimicpp::print(std::move(outIter), myChar.c);
    }
};

template <>
struct mimicpp::string_traits<MyString>
{
    using char_t = my_char;
    // explicitly use view-type which isn't printable as string
    using view_t = std::span<char_t const>;

    [[nodiscard]]
    static constexpr view_t view(MyString const& str) noexcept
    {
        return std::span{str.inner};
    }
};

template <>
struct mimicpp::string_traits<MyNonPrintableString>
{
    using char_t = char;
    // explicitly use view-type which isn't printable as string
    using view_t = std::span<char const>;

    [[nodiscard]]
    static constexpr view_t view(MyNonPrintableString const& str) noexcept
    {
        return std::span{str.inner};
    }
};

TEST_CASE(
    "print supports printing of custom char-types and even strings of custom char-type.",
    "[print]")
{
    SECTION("my_char can be printed.")
    {
        StringStreamT stream{};
        print(std::ostreambuf_iterator{stream}, my_char{'A'});
        CHECK_THAT(
            std::move(stream).str(),
            Catch::Matchers::Equals("A"));

        SECTION("And MyString can be printed.")
        {
            stream = StringStreamT{}; // clang-16 with libc++ doesn't clear by str()&&
            STATIC_REQUIRE(string<MyString>);

            // clang-format off
            print(
                std::ostreambuf_iterator{stream},
                MyString{{{'A'}, {'b'}, {'C'}}});
            // clang-format on
            CHECK_THAT(
                std::move(stream).str(),
                Catch::Matchers::Equals("\"AbC\""));
        }
    }
}

TEST_CASE(
    "print supports printing of non-printable strings of formattable char-type.",
    "[print]")
{
    STATIC_REQUIRE(string<MyNonPrintableString>);

    StringStreamT stream{};
    print(
        std::ostreambuf_iterator{stream},
        MyNonPrintableString{"AbC"});
    CHECK_THAT(
        std::move(stream).str(),
        Catch::Matchers::Equals("\"AbC\""));
}

TEST_CASE(
    "print supports printing of temporaries.",
    "[print]")
{
    SECTION("Something printable.")
    {
        StringStreamT stream{};
        print(std::ostreambuf_iterator{stream}, 42);
        CHECK_THAT(
            std::move(stream).str(),
            Catch::Matchers::Equals("42"));
    }

    SECTION("Something non-printable.")
    {
        StringStreamT stream{};
        print(std::ostreambuf_iterator{stream}, NonPrintable{});
        CHECK_THAT(
            std::move(stream).str(),
            Catch::Matchers::Equals("{?}"));
    }
}

TEST_CASE(
    "ValueCategory is printable.",
    "[print]")
{
    namespace Matches = Catch::Matchers;

    SECTION("When valid ValueCategory is given.")
    {
        auto const [expected, category] = GENERATE((table<StringT, ValueCategory>)({
            {"any",    ValueCategory::any   },
            {"rvalue", ValueCategory::rvalue},
            {"lvalue", ValueCategory::lvalue},
        }));

        CHECK_THAT(
            mimicpp::print(category),
            Matches::Equals(expected));
    }
}

TEST_CASE(
    "Constness is printable.",
    "[print]")
{
    namespace Matches = Catch::Matchers;

    SECTION("When valid Constness is given.")
    {
        auto const [expected, category] = GENERATE((table<StringT, Constness>)({
            {"any",     Constness::any      },
            {"const",   Constness::as_const },
            {"mutable", Constness::non_const},
        }));

        CHECK_THAT(
            mimicpp::print(category),
            Matches::Equals(expected));
    }
}

TEMPLATE_TEST_CASE(
    "wchar_t strings will be formatted as value range.",
    "[print]",
    std::wstring,
    std::wstring const,
    std::wstring_view,
    std::wstring_view const)
{
    auto const [expected, source] = GENERATE((table<std::string, wchar_t const*>)({
        {"L\"\"",                                                     L""         },
        {"L\"0x48, 0x65, 0x2c, 0x20, 0x6c, 0x6c, 0x6f\"",             L"He, llo"  },
        {"L\"0x20, 0x48, 0x65, 0x2c, 0x20, 0x6c, 0x6c, 0x6f, 0x20\"", L" He, llo "}
    }));

    StringStreamT out{};
    print(std::ostreambuf_iterator{out}, static_cast<TestType>(source));
    CHECK_THAT(
        std::move(out).str(),
        Catch::Matchers::Equals(expected));
}

TEMPLATE_TEST_CASE(
    "char8_t strings will be formatted as value range.",
    "[print]",
    std::u8string,
    std::u8string const,
    std::u8string_view,
    std::u8string_view const)
{
    auto const [expected, source] = GENERATE((table<std::string, char8_t const*>)({
        {"u8\"\"",                                                     u8""         },
        {"u8\"0x48, 0x65, 0x2c, 0x20, 0x6c, 0x6c, 0x6f\"",             u8"He, llo"  },
        {"u8\"0x20, 0x48, 0x65, 0x2c, 0x20, 0x6c, 0x6c, 0x6f, 0x20\"", u8" He, llo "}
    }));

    StringStreamT out{};
    print(std::ostreambuf_iterator{out}, static_cast<TestType>(source));
    CHECK_THAT(
        std::move(out).str(),
        Catch::Matchers::Equals(expected));
}

TEMPLATE_TEST_CASE(
    "char16_t strings will be formatted as value range.",
    "[print]",
    std::u16string,
    std::u16string const,
    std::u16string_view,
    std::u16string_view const)
{
    auto const [expected, source] = GENERATE((table<std::string, char16_t const*>)({
        {"u\"\"",                                                     u""         },
        {"u\"0x48, 0x65, 0x2c, 0x20, 0x6c, 0x6c, 0x6f\"",             u"He, llo"  },
        {"u\"0x20, 0x48, 0x65, 0x2c, 0x20, 0x6c, 0x6c, 0x6f, 0x20\"", u" He, llo "}
    }));

    StringStreamT out{};
    print(std::ostreambuf_iterator{out}, static_cast<TestType>(source));
    CHECK_THAT(
        std::move(out).str(),
        Catch::Matchers::Equals(expected));
}

TEMPLATE_TEST_CASE(
    "char32_t strings will be formatted as value range.",
    "[print]",
    std::u32string,
    std::u32string const,
    std::u32string_view,
    std::u32string_view const)
{
    auto const [expected, source] = GENERATE((table<std::string, char32_t const*>)({
        {"U\"\"",                                                     U""         },
        {"U\"0x48, 0x65, 0x2c, 0x20, 0x6c, 0x6c, 0x6f\"",             U"He, llo"  },
        {"U\"0x20, 0x48, 0x65, 0x2c, 0x20, 0x6c, 0x6c, 0x6f, 0x20\"", U" He, llo "}
    }));

    StringStreamT out{};
    print(std::ostreambuf_iterator{out}, static_cast<TestType>(source));
    CHECK_THAT(
        std::move(out).str(),
        Catch::Matchers::Equals(expected));
}

TEST_CASE(
    "std::filesystem::path is printable.",
    "[print]")
{
    std::filesystem::path const path = GENERATE(
        std::filesystem::path{},
        std::filesystem::path{"foo"},
        std::filesystem::path{"foo.cpp"},
        std::filesystem::path{"abc/foo.cpp"},
        std::filesystem::path{"/abc/def/foo.cpp"},
        // Mixes Latin-1, CJK and Greek characters, so no single Windows ANSI code page can represent it.
        // On Windows, path::string() converts to the active ANSI code page and will thus likely throw.
        std::filesystem::path{u8"\u00E4\u00F6\u00FC/\u65E5\u672C\u8A9E/\u0395\u03BB\u03BB\u03B7\u03BD\u03B9\u03BA\u03AC.txt"});

    // Do not use path.string() here, as that isn't guaranteed to be UTF-8 (and may even throw) on Windows.
    auto const u8String = path.u8string();
    std::string const pathString(u8String.cbegin(), u8String.cend());
    CAPTURE(pathString);

    CHECK_THAT(
        mimicpp::print(path),
        Catch::Matchers::Equals("\"" + pathString + "\""));
}
