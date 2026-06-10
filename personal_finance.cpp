// personal_finance.cpp — practical personal finance tracker & reporter
//
// Compile:   g++-15 -std=c++26 -o personal_finance personal_finance.cpp
// Run:       ./demo
//
// Shows modern C++ used in a real-world tool rather than isolated demos.

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <expected>
#include <flat_map>
#include <format>
#include <generator>
#include <numeric>
#include <optional>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

static_assert(__cplusplus >= 202400L, "C++26 required — pass -std=c++26");

// =============================================================================
// Domain types
// =============================================================================

enum class Category : uint8_t {
    Food, Transport, Housing, Entertainment,
    Health, Shopping, Salary, Other
};

// C++26: placeholder _ as discard — local helper
constexpr auto category_name(Category c) -> std::string_view {
    using enum Category;
    switch (c) {
        case Food:          return "Food";
        case Transport:     return "Transport";
        case Housing:       return "Housing";
        case Entertainment: return "Entertainment";
        case Health:        return "Health";
        case Shopping:      return "Shopping";
        case Salary:        return "Salary";
        default:            return "Other";
    }
}

struct Date {
    int year, month, day;

    auto operator<=>(Date const&) const = default; // C++20 spaceship
};

// C++20: designated initialisers
struct Transaction {
    Date     date;
    Category cat;
    // Positive = expense, Negative = income (Salary)
    double   amount;
    std::string description;
};

// =============================================================================
// Parsing with std::expected (C++23 monadic error handling)
// =============================================================================

auto parse_category(std::string_view s) -> std::expected<Category, std::string> {
    using enum Category;
    if (s == "Food")          return Food;
    if (s == "Transport")     return Transport;
    if (s == "Housing")       return Housing;
    if (s == "Entertainment") return Entertainment;
    if (s == "Health")        return Health;
    if (s == "Shopping")      return Shopping;
    if (s == "Salary")        return Salary;
    if (s == "Other")         return Other;
    return std::unexpected(std::format("unknown category: '{}'", s));
}

auto parse_transaction(std::string_view line) -> std::expected<Transaction, std::string> {
    // Expected format: "YYYY-MM-DD | Category | amount | description"
    auto parts = line | std::views::split('|')
                | std::ranges::to<std::vector<std::string>>();

    if (parts.size() < 4) {
        return std::unexpected(std::format("malformed line: '{}'", line));
    }

    // Trim whitespace helper
    auto trim = [](std::string& s) {
        auto v = s | std::views::drop_while(::isspace)
                   | std::views::reverse
                   | std::views::drop_while(::isspace)
                   | std::views::reverse;
        return std::string(v.begin(), v.end());
    };

    for (auto& p : parts) p = trim(p);

    auto date_strs = parts[0] | std::views::split('-')
                   | std::ranges::to<std::vector<std::string>>();

    if (date_strs.size() != 3) {
        return std::unexpected(std::format("bad date: '{}'", parts[0]));
    }

    std::vector<int> date_parts;
    for (auto& s : date_strs) {
        date_parts.push_back(std::stoi(s));
    }

    return parse_category(parts[1])
        .and_then([&](Category cat) -> std::expected<Transaction, std::string> {
            return Transaction{
                .date  = {date_parts[0], date_parts[1], date_parts[2]},
                .cat   = cat,
                .amount = std::stod(parts[2]),
                .description = std::string(parts[3])
            };
        });
}

// =============================================================================
// Data generation — C++20 coroutines (std::generator, co_yield)
// =============================================================================

// Pre-baked sample data for demo purposes
constexpr std::string_view sample_data[] = {
    "2025-01-03 | Food          | 45.50  | Groceries at Biedronka",
    "2025-01-03 | Transport     | 12.00  | Bus monthly pass",
    "2025-01-05 | Entertainment | 35.00  | Cinema tickets",
    "2025-01-08 | Salary        | -5200.00 | January salary",
    "2025-01-10 | Food          | 22.30  | Lunch with team",
    "2025-01-12 | Housing       | 1200.00 | Rent payment",
    "2025-01-15 | Shopping      | 250.00  | New headphones",
    "2025-01-18 | Health        | 80.00   | Dentist visit",
    "2025-01-20 | Transport     | 150.00  | Fuel",
    "2025-01-22 | Food          | 67.80   | Weekly groceries",
    "2025-01-25 | Entertainment | 45.00   | Streaming subs (3mo)",
    "2025-01-28 | Shopping      | 320.00  | Winter jacket",
    "2025-02-01 | Housing       | 1200.00 | Rent payment",
    "2025-02-02 | Food          | 52.10  | Groceries at Lidl",
    "2025-02-05 | Salary        | -5200.00 | February salary",
    "2025-02-06 | Transport     | 12.00  | Bus monthly pass",
    "2025-02-10 | Food          | 31.40  | Lunch out",
    "2025-02-14 | Entertainment | 120.00  | Valentine's dinner",
    "2025-02-18 | Health        | 150.00  | Prescription meds",
    "2025-02-20 | Shopping      | 180.00  | New running shoes",
    "2025-02-25 | Food          | 73.20  | Weekly groceries",
    "2025-02-28 | Transport     | 200.00  | Train ticket home",
};

// C++20: coroutine generator — lazily yields parsed transactions
auto load_transactions() -> std::generator<std::expected<Transaction, std::string>> {
    for (auto line : sample_data) {
        co_yield parse_transaction(line);
    }
}

// =============================================================================
// Analytics engine — C++23 ranges pipeline
// =============================================================================

// C++20: span for non-owning view
auto total_spent(std::span<Transaction const> txns) -> double {
    return std::ranges::fold_left(
        txns | std::views::filter([](auto& t) { return t.amount > 0; }),
        0.0,
        [](double acc, auto& t) { return acc + t.amount; }
    );
}

auto total_income(std::span<Transaction const> txns) -> double {
    return std::ranges::fold_left(
        txns | std::views::filter([](auto& t) { return t.amount < 0; }),
        0.0,
        [](double acc, auto& t) { return acc - t.amount; } // flip sign
    );
}

// C++23: flat_map for cache-friendly aggregation by category
auto spending_by_category(std::span<Transaction const> txns)
    -> std::flat_map<Category, double>
{
    std::flat_map<Category, double> result;
    for (auto& t : txns) {
        if (t.amount > 0) result[t.cat] += t.amount;
    }
    return result;
}

// C++23: ranges + chunk_by to group by month
auto spending_by_month(std::span<Transaction const> txns)
    -> std::vector<std::tuple<int, int, double>> // (year, month, total)
{
    // Sort for chunk_by (must be contiguous)
    auto sorted = txns
                | std::views::filter([](auto& t) { return t.amount > 0; })
                | std::ranges::to<std::vector<Transaction>>();

    std::ranges::sort(sorted, {}, [](auto& t) {
        return std::tuple(t.date.year, t.date.month);
    });

    auto groups = sorted
                | std::views::chunk_by([](auto& a, auto& b) {
                      return a.date.year == b.date.year
                          && a.date.month == b.date.month;
                  });

    std::vector<std::tuple<int, int, double>> result;
    for (auto group : groups) {
        double total = std::ranges::fold_left(
            group, 0.0,
            [](double acc, auto& t) { return acc + t.amount; }
        );
        auto& first = *group.begin();
        result.emplace_back(first.date.year, first.date.month, total);
    }
    return result;
}

// C++23: top-N largest expenses
auto top_expenses(std::span<Transaction const> txns, std::size_t n)
    -> std::vector<Transaction>
{
    return txns
         | std::views::filter([](auto& t) { return t.amount > 0; })
         | std::views::take(n)
         | std::ranges::to<std::vector<Transaction>>();
}

// =============================================================================
// Report formatter — C++20 std::format / C++23 std::print
// =============================================================================

void print_header(std::string_view title) {
    std::println("");
    std::println("┌{:─^{}}┐", "", std::size(title) + 2);
    std::println("│ {} │", title);
    std::println("└{:─^{}}┘", "", std::size(title) + 2);
}

void print_report(std::span<Transaction const> txns) {
    print_header("PERSONAL FINANCE REPORT");

    // -----------------------------------------------------------------
    // Summary
    // -----------------------------------------------------------------
    auto spent  = total_spent(txns);
    auto income = total_income(txns);
    auto balance = income - spent;

    std::println("  Total income : {:>10.2f} PLN", income);
    std::println("  Total spent  : {:>10.2f} PLN", spent);
    std::println("  Net balance  : {:>+10.2f} PLN", balance);

    // -----------------------------------------------------------------
    // Spending by category with a bar chart
    // -----------------------------------------------------------------
    print_header("SPENDING BY CATEGORY");

    auto by_cat = spending_by_category(txns);
    // Build sortable vector from flat_map entries
    std::vector<std::pair<Category, double>> sorted_cats;
    for (auto [cat, total] : by_cat) {
        sorted_cats.emplace_back(cat, total);
    }

    std::ranges::sort(sorted_cats, std::greater{}, &std::pair<Category, double>::second);

    // C++20: designated initialisers in action
    constexpr struct { int width; } bar_style{.width = 30};

    for (auto& [cat, total] : sorted_cats) {
        int bar_len = static_cast<int>(bar_style.width * total / spent);
        std::string bar;
        for (int i = 0; i < bar_len; ++i) bar += "█";

        // C++20: format with alignment and precision
        std::println("  {:>13} │ {:8.2f} │ {}",
                     category_name(cat), total, bar);
    }

    // -----------------------------------------------------------------
    // Top expenses
    // -----------------------------------------------------------------
    print_header("TOP EXPENSES");

    // C++23: zip + enumerate for indexed display
    auto sorted_txns = txns
                     | std::views::filter([](auto& t) { return t.amount > 0; })
                     | std::ranges::to<std::vector<Transaction>>();

    std::ranges::sort(sorted_txns, std::greater{}, &Transaction::amount);

    for (auto [idx, t] : sorted_txns
                       | std::views::take(5)
                       | std::views::enumerate)
    {
        std::println("  #{}. {:>10} | {:>8.2f} PLN | {:04d}-{:02d}-{:02d}",
                     idx + 1, t.description, t.amount,
                     t.date.year, t.date.month, t.date.day);
    }

    // -----------------------------------------------------------------
    // Monthly breakdown
    // -----------------------------------------------------------------
    print_header("MONTHLY BREAKDOWN");

    for (auto [year, month, total] : spending_by_month(txns)) {
        // C++20: fold expression alternative — just print each month
        std::println("  {:04d}-{:02d} │ {:10.2f} PLN", year, month, total);
    }

    // -----------------------------------------------------------------
    // C++23: size_t literal suffix (uz) for indexing
    // -----------------------------------------------------------------
    std::println("");
    constexpr auto tx_count = std::size(sample_data);
    std::println("  Processed {}uz transactions", tx_count);
}

// =============================================================================
// Interactive query tool — using modern features practically
// =============================================================================

void run_queries(std::span<Transaction const> txns) {
    print_header("QUERY TOOL");

    // C++26: placeholder variables (_) in structured bindings
    // Find the most expensive Food transaction
    auto food_txns = txns
                   | std::views::filter([](auto& t) {
                         return t.cat == Category::Food && t.amount > 0;
                     })
                   | std::ranges::to<std::vector<Transaction>>();

    if (!food_txns.empty()) {
        std::ranges::sort(food_txns, std::greater{}, &Transaction::amount);

        // C++23: monadic optional — safely access first element
        auto most_expensive = std::optional(food_txns.front())
            .and_then([](auto t) -> std::optional<Transaction> {
                return t.amount > 50 ? std::optional(t) : std::nullopt;
            })
            .transform([](auto t) {
                return std::format("Most expensive food: {} ({:.2f} PLN)",
                                   t.description, t.amount);
            });

        std::println("  {}", most_expensive.value_or(
            "No food expense over 50 PLN found."
        ));
    }

    // ---- Daily average spending per month
    std::println("");
    std::println("  Daily averages:");
    for (auto [year, month, total] : spending_by_month(txns)) {
        // Approximate days in month (C++20: consteval)
        constexpr auto days_in_month = [](int m) consteval -> int {
            // Simplified: all months ~30 days for demo
            return 30;
        };
        std::println("    {:04d}-{:02d}: {:6.2f} PLN/day",
                     year, month, total / 30.0);
    }
}

// =============================================================================
// Benchmarks — C++20 jthread + chrono
// =============================================================================

void run_benchmark(std::span<Transaction const> txns) {
    using namespace std::chrono_literals;

    print_header("PERFORMANCE NOTE");

    // Simulate a timed operation with jthread (auto-joining RAII thread)
    auto start = std::chrono::steady_clock::now();

    // Process 10k iterations to show ranges are fast even with lazy evaluation
    double sum = 0.0;
    for (int i = 0; i < 10'000; ++i) {
        sum += total_spent(txns);
    }

    auto elapsed = std::chrono::steady_clock::now() - start;
    auto ms = std::chrono::duration<double, std::milli>(elapsed).count();

    std::println("  10k iterations of total_spent(): {:.2f} ms", ms);
    std::println("  (ignore sum: {:.0f})", sum);

    // C++26: saturation arithmetic demo (prevent overflow in counters)
    auto safe_count = std::add_sat(std::uint32_t(0xFFFFFFF0), std::uint32_t(0x20));
    std::println("  Saturation add demo: 0x{:08X} (clamped to UINT32_MAX)", safe_count);
}

// =============================================================================
// C++26: compile-time metadata via #embed
// =============================================================================

#if __has_embed("personal_finance.cpp")
constexpr auto embed_version() -> std::string_view {
    // Embed first 64 bytes of this source as a fingerprint
    constexpr std::array<unsigned char, 64> fingerprint = {
        #embed "personal_finance.cpp" limit(64)
    };
    // Return as string_view — just for demo of #embed
    return std::string_view(reinterpret_cast<char const*>(fingerprint.data()), 8);
}
#endif

// =============================================================================
// Main
// =============================================================================

auto main() -> int {
    std::println("╔══════════════════════════════════════════════╗");
    std::println("║  Personal Finance Tracker v1.0              ║");
    std::println("║  Modern C++20/23/26 — practical use         ║");
    std::println("╚══════════════════════════════════════════════╝");

    // -------------------------------------------------------------------
    // C++20: coroutine generator — lazy loading
    // -------------------------------------------------------------------
    std::vector<Transaction> transactions;
    std::vector<std::string> errors;

    for (auto result : load_transactions()) {
        // C++23: monadic expected — handle success/error cleanly
        if (result) {
            transactions.push_back(std::move(*result));
        } else {
            errors.push_back(std::move(result.error()));
        }
    }

    // Report parsing results
    if (!errors.empty()) {
        std::println("\n⚠ {} parsing errors:", errors.size());
        // C++23: zip + enumerate for indexed error list
        for (auto [idx, err] : errors | std::views::enumerate) {
            std::println("  [{}] {}", idx, err);
        }
    }

    // C++20: span — pass data without copying
    std::span txns{transactions};

    // -------------------------------------------------------------------
    // Main report
    // -------------------------------------------------------------------
    print_report(txns);

    // -------------------------------------------------------------------
    // Interactive queries
    // -------------------------------------------------------------------
    run_queries(txns);

    // -------------------------------------------------------------------
    // Performance note
    // -------------------------------------------------------------------
    run_benchmark(txns);

    // #embed fingerprint
#if __has_embed("personal_finance.cpp")
    std::println("\n  Build fingerprint: {}", embed_version());
#endif

    std::println("\n✓ Report generated successfully.");
}
