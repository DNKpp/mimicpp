//          Copyright Dominic (DNKpp) Koepke 2024-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#ifndef MIMICPP_PRINTING_STATE_COMMON_TYPES_HPP
#define MIMICPP_PRINTING_STATE_COMMON_TYPES_HPP

#pragma once

#include "mimic++/Fwd.hpp"
#include "mimic++/String.hpp"
#include "mimic++/TypeTraits.hpp" // uint_with_size
#include "mimic++/config/Config.hpp"
#include "mimic++/printing/Format.hpp"
#include "mimic++/printing/Fwd.hpp"
#include "mimic++/printing/PathPrinter.hpp"
#include "mimic++/printing/state/Print.hpp"
#include "mimic++/printing/type/PrintType.hpp"
#include "mimic++/utilities/C++20Compatibility.hpp"
#include "mimic++/utilities/C++23Backports.hpp" // unreachable
#include "mimic++/utilities/SourceLocation.hpp"

#ifndef MIMICPP_DETAIL_IS_MODULE
    #include <algorithm>
    #include <bit>
    #include <concepts>
    #include <cstddef>
    #include <filesystem>
    #include <iterator>
    #include <memory>
    #include <optional>
    #include <type_traits>
    #include <utility>
    #include <variant>
#endif

namespace mimicpp::printing::detail
{
    template <print_iterator OutIter>
    constexpr OutIter print_source_location(OutIter out, std::string_view const filePath, std::size_t const line, std::string_view const function)
    {
        out = format::format_to(std::move(out), "`");
        out = print_path(std::move(out), filePath);
        out = format::format_to(std::move(out), ":{}`, `", line);
        out = type::prettify_function(std::move(out), StringT{function});
        out = format::format_to(std::move(out), "`");

        return out;
    }
}

#ifdef __cpp_lib_source_location
    #ifndef MIMICPP_DETAIL_IS_MODULE
        #include <source_location>
    #endif

template <>
struct mimicpp::printing::detail::state::common_type_printer<std::source_location>
{
    template <print_iterator OutIter>
    static constexpr OutIter print(OutIter out, std::source_location const& loc)
    {
        return detail::print_source_location(
            std::move(out),
            loc.file_name(),
            loc.line(),
            loc.function_name());
    }
};
#endif

namespace mimicpp::printing::detail::state
{
    template <>
    struct common_type_printer<util::SourceLocation>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, util::SourceLocation const& loc)
        {
            return detail::print_source_location(
                std::move(out),
                loc.file_name(),
                loc.line(),
                loc.function_name());
        }
    };

    template <>
    struct common_type_printer<std::nullopt_t>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, [[maybe_unused]] std::nullopt_t const)
        {
            return format::format_to(std::move(out), "nullopt");
        }
    };

    template <typename T>
    struct common_type_printer<std::optional<T>>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, auto& opt)
        {
            if (opt)
            {
                return mimicpp::print(std::move(out), *opt);
            }

            return mimicpp::print(std::move(out), std::nullopt);
        }
    };

    template <>
    struct common_type_printer<std::monostate>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, [[maybe_unused]] std::monostate const)
        {
            return format::format_to(std::move(out), "monostate");
        }
    };

    template <typename... Ts>
    struct common_type_printer<std::variant<Ts...>>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, auto& variant)
        {
            out = format::format_to(std::move(out), "(");

            if (!variant.valueless_by_exception())
            {
                out = std::visit(
                    [&](auto& inner) { return mimicpp::print(std::move(out), inner); },
                    variant);
            }

            out = format::format_to(std::move(out), ")");

            return out;
        }
    };

    template <>
    struct common_type_printer<std::nullptr_t>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, [[maybe_unused]] std::nullptr_t const ptr)
        {
            return format::format_to(std::move(out), "nullptr");
        }
    };

    template <typename T>
    struct common_type_printer<T*>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, T const* ptr)
        {
            if (ptr)
            {
                auto const value = util::bit_cast<std::uintptr_t>(ptr);
                if constexpr (4u < sizeof(std::uintptr_t))
                {
                    return format::format_to(std::move(out), "0x{:0>16x}", value);
                }
                else
                {
                    return format::format_to(std::move(out), "0x{:0>8x}", value);
                }
            }

            return mimicpp::print(std::move(out), nullptr);
        }
    };

    // Member-pointers are very special. They are not actual pointers and have varying size.
    template <typename Ptr>
        requires std::is_member_pointer_v<Ptr>
    struct common_type_printer<Ptr>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, auto ptr)
        {
            if (!ptr)
            {
                return mimicpp::print(std::move(out), nullptr);
            }

            auto const bytes = util::bit_cast<std::array<std::byte, sizeof(Ptr)>>(ptr);
            out = format::format_to(std::move(out), "0x");
            for (std::byte const b : bytes)
            {
                out = format::format_to(std::move(out), "{:02x}", std::to_integer<unsigned>(b));
            }

            return out;
        }
    };

    template <typename T>
    concept smart_pointer = requires(T const& ptr) {
        typename T::element_type;
        { ptr.get() } -> std::convertible_to<typename T::element_type*>;
    };

    template <smart_pointer T>
    struct common_type_printer<T>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, T const& ptr)
        {
            return mimicpp::print(std::move(out), ptr.get());
        }
    };

    template <typename T>
    struct common_type_printer<std::weak_ptr<T>>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, std::weak_ptr<T> const& ptr)
        {
            // empty: no control block, i.e. ownership-equivalent to a default-constructed weak_ptr
            if (std::weak_ptr<T> const empty{};
                !ptr.owner_before(empty)
                && !empty.owner_before(ptr))
            {
                return mimicpp::print(std::move(out), nullptr);
            }

            if (auto const shared = ptr.lock())
            {
                return mimicpp::print(std::move(out), shared);
            }

            return format::format_to(std::move(out), "expired");
        }
    };

    template <string String>
    struct common_type_printer<String>
    {
        template <std::common_reference_with<String> T, print_iterator OutIter>
        static constexpr OutIter print(OutIter out, T& str)
        {
            if constexpr (auto constexpr prefix = string_literal_prefix<string_char_t<String>>; !std::ranges::empty(prefix))
            {
                out = std::ranges::copy(prefix, std::move(out)).out;
            }

            out = format::format_to(std::move(out), "\"");

            if constexpr (std::same_as<CharT, string_char_t<String>>)
            {
                out = std::ranges::copy(
                          string_traits<String>::view(str),
                          std::move(out))
                          .out;
            }
            // required for custom char types
            else if constexpr (printer_for<custom::Printer<string_char_t<String>>, OutIter, string_char_t<String>>)
            {
                for (custom::Printer<string_char_t<String>> printer{};
                     string_char_t<String> const& c : string_traits<String>::view(str))
                {
                    out = printer.print(std::move(out), c);
                }
            }
            else
            {
                constexpr auto to_dump = [](string_char_t<String> const& c) noexcept {
                    using intermediate_t = uint_with_size_t<sizeof c>;
                    return util::bit_cast<intermediate_t>(c);
                };

                auto view = string_traits<std::remove_cvref_t<T>>::view(std::forward<T>(str));
                auto const end = std::ranges::end(view);
                if (auto const iter = std::ranges::begin(view);
                    iter != end)
                {
                    out = format::format_to(
                        std::move(out),
                        "{:#x}",
                        to_dump(*iter));

                    std::ranges::for_each(
                        std::ranges::next(iter),
                        end,
                        [&](string_char_t<String> const& character) {
                            out = format::format_to(
                                std::move(out),
                                ", {:#x}",
                                to_dump(character));
                        });
                }
            }

            return format::format_to(std::move(out), "\"");
        }
    };

    template <>
    struct common_type_printer<std::filesystem::path>
    {
        template <print_iterator OutIter>
        static OutIter print(OutIter out, std::filesystem::path const& path)
        {
            // On Windows, path::string() would convert to the active ANSI code page and thus likely throws,
            // if the path contains Unicode characters.
            auto const u8String = path.u8string();
            return mimicpp::print(
                std::move(out),
                std::string_view{reinterpret_cast<char const*>(u8String.data()), u8String.size()});
        }
    };

    template <>
    struct common_type_printer<ValueCategory>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, ValueCategory const category)
        {
            constexpr auto toString = [](ValueCategory const cat) -> StringViewT {
                switch (cat)
                {
                case ValueCategory::lvalue: return {"lvalue"};
                case ValueCategory::rvalue: return {"rvalue"};
                case ValueCategory::any:
                    return {"any"};
                    // GCOVR_EXCL_START
                default:
                    util::unreachable();
                    // GCOVR_EXCL_STOP
                }
            };

            return std::ranges::copy(toString(category), std::move(out)).out;
        }
    };

    template <>
    struct common_type_printer<Constness>
    {
        template <print_iterator OutIter>
        static constexpr OutIter print(OutIter out, Constness const constness)
        {
            constexpr auto toString = [](Constness const value) -> StringViewT {
                switch (value)
                {
                case Constness::non_const: return {"mutable"};
                case Constness::as_const:  return {"const"};
                case Constness::any:
                    return {"any"};
                    // GCOVR_EXCL_START
                default:
                    util::unreachable();
                    // GCOVR_EXCL_STOP
                }
            };

            return std::ranges::copy(toString(constness), std::move(out)).out;
        }
    };
}

#endif
