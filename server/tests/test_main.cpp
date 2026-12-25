#include "tf_test.hpp"

#include "common/log.hpp"

#include <sstream>

#if defined(_WIN32)
#include <crtdbg.h>
#include <cstdlib>
#endif

int main(int argc, char** argv) {
#if defined(_WIN32)
    // A failed assert() must print and exit, never open a dialog box that
    // blocks an unattended test run.
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
#endif
    // Tests must not spam the console with server logs: send them to a sink.
    static std::ostringstream sink;
    tf::log::init("tests", tf::log::Level::debug, &sink);
    // tf_tests.exe [filter] | tf_tests.exe --shard 2/4
    if (argc > 2 && std::string(argv[1]) == "--shard") {
        const auto shard = tf::test::parse_shard(argv[2]);
        if (!shard) {
            std::cerr << "--shard needs index/count, like 2/4\n";
            return 2;
        }
        return tf::test::run_all(nullptr, *shard);
    }
    return tf::test::run_all(argc > 1 ? argv[1] : nullptr);
}
