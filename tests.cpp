#include "planner.hpp"
#include "report.hpp"

#include <iostream>
#include <sstream>
#include <string_view>
#include <vector>
#include <iostream>

namespace {

int failures = 0;

void expect(bool condition, std::string_view name) {
    if (!condition) {
        std::cerr << "FAIL: " << name << '\n';
        ++failures;
    }
}

void test_small_job() {
    const std::vector<Job> jobs{{1, 4, 2, true, Priority::normal}};
    const auto plan = make_plan(jobs, 10);
    expect(plan.scheduled.size() == 1, "one job scheduled");
    expect(plan.remaining_sheets == 6, "four sheets used");
    const auto report = summarize(plan, 200'000);
    expect(report.total_sheets == 4, "report sheet total");
    expect(report.total_cost_micros == 800'000, "report cost total");
}

void test_bad_job_and_exact_budget() {
    const std::vector<Job> jobs{
        {11, 0, 1, false, Priority::urgent},
        {12, 2, 1, false, Priority::normal},
    };
    std::ostringstream log;
    const auto plan = make_plan(jobs, 2, {LogLevel::info, &log});
    expect(plan.invalid == std::vector<int>{11}, "zero pages is invalid");
    expect(plan.scheduled.size() == 1, "exact budget fits");
    expect(plan.remaining_sheets == 0, "no sheets left");
    expect(log.str().find("WARN event=invalid_job job_id=11") != std::string::npos,
           "invalid-job diagnostic includes ID");
}

struct Scenario {
    std::vector<Job> jobs;
    int sheet_budget;
    int price_per_sheet_micros;
};
void buffer_overflow_and_copies_boundary_check() {
    std::ostringstream log;
    Scenario scenario = {{{100, 100, 50, false, Priority::normal}}, 5000, 1'000'000};
    const auto plan = make_plan(scenario.jobs, scenario.sheet_budget, {LogLevel::info, &log});
    const auto report = summarize(plan, scenario.price_per_sheet_micros);
    expect(plan.invalid.size() == 0, "a request with 50 copies has been defined as invalid");
    expect(report.total_cost_micros == static_cast<long>(5000) * static_cast<long>(1'000'000), "buffer overflow");
}
}


int main() {
    test_small_job();
    test_bad_job_and_exact_budget();
    buffer_overflow_and_copies_boundary_check();
    // Call your regression tests here and use expect() for their assertions.
    if (failures != 0) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "All checks passed\n";
    return 0;
}
