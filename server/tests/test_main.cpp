#include "tf_test.hpp"

#include "common/log.hpp"

#include <sstream>

int main() {
    // Tests must not spam the console with server logs: send them to a sink.
    static std::ostringstream sink;
    tf::log::init("tests", tf::log::Level::debug, &sink);
    return tf::test::run_all();
}
