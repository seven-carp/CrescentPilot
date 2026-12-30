#include <iostream>
#include <string_view>

#ifdef CRESCENT_TEST_COGNITION
int runCognitionTests();
#endif
#ifdef CRESCENT_TEST_SENSE
int runSenseTests();
#endif
#ifdef CRESCENT_TEST_CONTRACTS
int runContractTests();
#endif

#ifdef CRESCENT_TEST_CLIENT
int runClientTests();
#endif
#ifdef CRESCENT_TEST_INTEGRATION
int runIntegrationTests();
#endif

int main(int argc, char** argv) {
    const struct { const char* name; int (*run)(); } suites[] = {
#ifdef CRESCENT_TEST_CONTRACTS
        {"contracts", runContractTests},
#endif
#ifdef CRESCENT_TEST_COGNITION
        {"cognition", runCognitionTests},
#endif
#ifdef CRESCENT_TEST_SENSE
        {"sense", runSenseTests},
#endif
#ifdef CRESCENT_TEST_CLIENT
        {"client", runClientTests},
#endif
#ifdef CRESCENT_TEST_INTEGRATION
        {"integration", runIntegrationTests},
#endif
    };
    const std::string_view selected = argc == 1 ? "all" : argv[1];
    bool matched = false;
    bool failed = false;
    for (const auto& suite : suites) {
        if (argc > 2 || (selected != "all" && selected != suite.name)) continue;
        matched = true;
        const int result = suite.run();
        std::cout << suite.name << (result == 0 ? ": PASS\n" : ": FAIL\n");
        if (result != 0) failed = true;
    }
    if (!matched) {
        std::cerr << "Usage: " << argv[0] << " [all";
        for (const auto& suite : suites) std::cerr << '|' << suite.name;
        std::cerr << "]\n";
        return 2;
    }
    return failed ? 1 : 0;
}
