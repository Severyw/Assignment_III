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
void buffer_overflow() {
    std::ostringstream log;
    Scenario scenario = {{{101, 99, 49, false, Priority::normal}}, 5000, 1'000'000};
    const auto plan = make_plan(scenario.jobs, scenario.sheet_budget, {LogLevel::info, &log});
    const auto report = summarize(plan, scenario.price_per_sheet_micros);
    expect(report.total_cost_micros == 4'851'000'000, "int overflow");
}

void test_duplex_work() {
    std::ostringstream log;
    Scenario scenario = {
        {
            {101, 5, 2, true, Priority::normal}
        }, 8, 1'000'000};
    const auto plan = make_plan(scenario.jobs, scenario.sheet_budget, {LogLevel::info, &log});
    expect(plan.remaining_sheets == 2, "duplex requests occupy the wrong number of sheets");
}

void test_odd_duplex_work() {
    std::ostringstream log;
    Scenario scenario = {
        {
            {102, 5, 3, true, Priority::normal}
        }, 10, 1'000'000};
    const auto plan = make_plan(scenario.jobs, scenario.sheet_budget, {LogLevel::info, &log});
    expect(plan.remaining_sheets == 1, "duplex requests occupy the wrong number of sheets");
}

void budget_test() {
    std::ostringstream log;
    Scenario scenario = {
        {
            {101, 5, 1, false, Priority::normal},
            {102, 5, 1, false, Priority::normal},
            {103, 3, 1, false, Priority::normal}
        }, 8, 1'000'000};
    const auto plan = make_plan(scenario.jobs, scenario.sheet_budget, {LogLevel::info, &log});
    expect(plan.deferred[0] == 102, "a requests with more sheets than available is accepted");
    expect(plan.scheduled.size() == 2, "wrong deferred list size");
}

void test_prioritize() {
    std::ostringstream log;
    Scenario scenario = {
        {
            {201, 5, 1, false, Priority::normal},
            {202, 5, 1, false, Priority::urgent},
            {203, 3, 1, false, Priority::normal}
        }, 8, 1'000'000};
    const auto plan = make_plan(scenario.jobs, scenario.sheet_budget, {LogLevel::info, &log});
    expect(plan.deferred[0] == 201 && plan.deferred.size() == 1 &&
        plan.scheduled[0].id == 202 && plan.scheduled.size() == 2, "prioritize error");
}

void boundary_check() {
    std::vector<int> expected_plan_invalid = {401, 404, 405, 408};
    std::vector<int> expected_plan_scheduled = {402, 403, 406, 407};
    std::ostringstream log;
    Scenario scenario = {
        {
            {401, 0, 2, false, Priority::normal},
            {402, 1, 2, false, Priority::normal},
            {403, 100, 2, false, Priority::normal},
            {404, 101, 2, false, Priority::normal},
            {405, 2, 0, false, Priority::normal},
            {406, 2, 1, false, Priority::normal},
            {407, 2, 50, false, Priority::normal},
            {408, 2, 51, false, Priority::normal},
        }, 5000, 5
    };
    const auto plan = make_plan(scenario.jobs, scenario.sheet_budget, {LogLevel::info, &log});
    expect(plan.invalid == expected_plan_invalid, "wrong boundary check");
    if (plan.scheduled.size() == expected_plan_scheduled.size()) {
        for (size_t i = 0; i < plan.scheduled.size(); i++) {
            expect(plan.scheduled[i].id == expected_plan_scheduled[i], "wrong boundary check");
        }
    } else {
        expect(false, "wrong boundary check");
    }
}

void perfect_budget_fill() {
    std::ostringstream log;
    Scenario scenario = {
        {
            {501, 11, 2, false, Priority::normal},
            {502, 13, 1, false, Priority::normal}
        },
        35, 5
    };
    const auto plan = make_plan(scenario.jobs, scenario.sheet_budget, {LogLevel::info, &log});
    expect(plan.scheduled.size() == 2, "a requests with perfect fill in budget have been defined as invalid");
}

struct {
    std::vector<int> scheduled = {202, 203};
    std::vector<int> deferred = {201};
    std::vector<int> invalid = {};
} check_plan;

void test_prioritize_log_debug() {
    std::ostringstream log;
    Scenario scenario = {
        {
            {201, 5, 1, false, Priority::normal},
            {202, 5, 1, false, Priority::urgent},
            {203, 3, 1, false, Priority::normal}
        },
        8, 5
    };
    const auto plan = make_plan(scenario.jobs, scenario.sheet_budget, {LogLevel::debug, &log});
    expect(log.str().find("DEBUG event=prioritized job_id=202 position=0") != std::string::npos, "DEBUG display invalid log");
    for (size_t i = 0; i < plan.scheduled.size(); i++) {
        expect(plan.scheduled[i].id == check_plan.scheduled[i], " change scheduled list");
    }
    expect(plan.deferred == check_plan.deferred, "debug log change deferred list");
    expect(plan.invalid == check_plan.invalid, "debug log change invalid list");
}

void test_prioritize_log_info() {
    std::ostringstream log;
    Scenario scenario = {
        {
            {201, 5, 1, false, Priority::normal},
            {202, 5, 1, false, Priority::urgent},
            {203, 3, 1, false, Priority::normal}
        },
        8, 5
    };
    const auto plan = make_plan(scenario.jobs, scenario.sheet_budget, {LogLevel::info, &log});
    expect(log.str().find("DEBUG event=prioritized job_id=202 position=0") == std::string::npos, "INFO display invalid log");
    for (size_t i = 0; i < plan.scheduled.size(); i++) {
        expect(plan.scheduled[i].id == check_plan.scheduled[i], "info log change scheduled list");
    }
    expect(plan.deferred == check_plan.deferred, "info log change deferred list");
    expect(plan.invalid == check_plan.invalid, "info log change invalid list");
}

void test_prioritize_log_off() {
    std::ostringstream log;
    Scenario scenario = {
        {
            {201, 5, 1, false, Priority::normal},
            {202, 5, 1, false, Priority::urgent},
            {203, 3, 1, false, Priority::normal}
        },
        8, 5
    };
    const auto plan = make_plan(scenario.jobs, scenario.sheet_budget, {LogLevel::off, &log});
    expect(log.str().empty(), "OFF display invalid log");
    for (size_t i = 0; i < plan.scheduled.size(); i++) {
        expect(plan.scheduled[i].id == check_plan.scheduled[i], "off log change scheduled list");
    }
    expect(plan.deferred == check_plan.deferred, "off log change deferred list");
    expect(plan.invalid == check_plan.invalid, "off log change invalid list");
}
}


int main() {
    test_small_job();
    test_bad_job_and_exact_budget();
    buffer_overflow();
    test_duplex_work();
    test_odd_duplex_work();
    budget_test();
    test_prioritize();
    boundary_check();
    perfect_budget_fill();
    test_prioritize_log_debug();
    test_prioritize_log_info();
    test_prioritize_log_off();
    // Call your regression tests here and use expect() for their assertions.
    if (failures != 0) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "All checks passed\n";
    return 0;
}
