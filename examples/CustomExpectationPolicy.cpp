// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include "mimic++/Mock.hpp"
#include "mimic++/expectation/policies/FinalizerPolicies.hpp"

#include <tuple>

namespace
{
    //! [custom expectation policy definition]
    struct SpendExactly
    {
        int remaining{};

        // Several expectations may match the same call. Only inspect the budget here.
        [[nodiscard]]
        mimicpp::expectation::MatchResult matches(mimicpp::call::Info<bool, int> const& call) const
        {
            int const amount = std::get<0>(call.args).get();
            if (0 < amount && amount <= remaining)
            {
                return mimicpp::expectation::MatchSuccess{};
            }

            return mimicpp::expectation::MatchFailure{.description = "Expected a positive amount within the remaining budget."};
        }

        // Only the selected expectation consumes the call.
        void consume(mimicpp::call::Info<bool, int> const& call) noexcept
        {
            remaining -= std::get<0>(call.args).get();
        }

        [[nodiscard]]
        bool is_satisfied() const noexcept
        {
            return 0 == remaining;
        }
    };

    static_assert(mimicpp::expectation::expectation_policy_for<SpendExactly, bool(int)>);
    //! [custom expectation policy definition]
}

TEST_CASE(
    "A custom expectation policy can track a budget across calls.",
    "[example][example::expectation]")
{
    //! [custom expectation policy usage]
    using mimicpp::matches::_;
    namespace expect = mimicpp::expect;
    namespace finally = mimicpp::finally;

    mimicpp::Mock<bool(int)> trySpend{};

    SCOPED_EXP trySpend.expect_call(_)
        and expect::any_times()
        and finally::returns(false);

    {
        // When both expectations match, the one in this inner scope takes precedence.
        // Leave the number of calls open. The policy requires the full budget to be spent.
        mimicpp::ScopedExpectation const budget = trySpend.expect_call(_)
            and expect::any_times()
            and SpendExactly{10}
            and finally::returns(true);

        REQUIRE_FALSE(budget.is_satisfied());
        REQUIRE_FALSE(trySpend(0));
        REQUIRE(trySpend(4));
        REQUIRE_FALSE(trySpend(7)); // Only 6 remain. The fallback handles this call.
        REQUIRE_FALSE(budget.is_satisfied());
        REQUIRE(trySpend(6));
        REQUIRE(budget.is_satisfied());
        REQUIRE_FALSE(trySpend(1));
    }

    REQUIRE_FALSE(trySpend(4)); // Only the outer fallback remains.
    //! [custom expectation policy usage]
}
