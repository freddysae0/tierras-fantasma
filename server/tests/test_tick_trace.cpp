#include "tf_test.hpp"

#include "game/tick_trace.hpp"
#include "support/temp_dir.hpp"

#include <fstream>
#include <sstream>

TF_TEST(tick_trace_is_off_until_opened_and_writes_one_line_per_tick) {
    const auto dir = tf::test::temp_dir("tick_trace");
    const auto path = dir / "ticks.csv";
    tf::TickTrace trace;
    TF_CHECK(!trace.enabled());
    trace.write(1, 2, {}, 0);  // no file: nothing happens

    TF_CHECK(trace.open(path.string()));
    trace.write(1000, 60, {10, 20, 15, 5, 10}, 3);
    std::ifstream file(path);
    std::stringstream text;
    text << file.rdbuf();
    TF_CHECK_EQ(text.str(), std::string("at_us,work_us,poll_us,sessions_us,systems_us,db_us,flush_us,players\n1000,60,10,20,15,5,10,3\n"));
    TF_CHECK(!tf::TickTrace{}.open((dir / "no" / "such" / "folder.csv").string()));
}
