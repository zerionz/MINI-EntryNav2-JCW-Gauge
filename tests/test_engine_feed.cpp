#include <assert.h>
#include <string.h>
#include "engine_feed.hpp"

int main() {
    ga::feed::Data data;
    const char *good =
        "OK ENGINE_FEED V=1 POLLING=1 MOCK=0 MOST=1\n"
        "BOOST_BAR=1.1000,120\nIAT_C=48.0000,80\nOIL_PRESS_BAR=3.2000,90\n"
        "BATTERY_V=14.2000,90\nRAIL_BAR=--\nLAMBDA=0.9200,100\n"
        "AFR=13.5200,100\nTIMING_DEG=12.0000,100\nSTFT_PCT=-2.0000,100\n"
        "LTFT_PCT=3.0000,100\nMAF_GPS=100.0000,6000\nLOAD_PCT=82.0000,100\n"
        "RON=97.8000,60000\n";
    assert(ga::feed::parse(good, data));
    assert(data.ok[jcw::kBoost] && data.value[jcw::kBoost] == 1.1);
    assert(data.ok[jcw::kBatteryV] && data.value[jcw::kBatteryV] == 14.2);
    assert(!data.ok[jcw::kRailPress] && !data.ok[jcw::kMaf]);
    assert(data.ok[jcw::kRon]);
    ga::feed::Data rejected;
    assert(!ga::feed::parse("OK ENGINE_FEED V=1 POLLING=0 MOCK=0 MOST=1\n", rejected));
    assert(!ga::feed::parse("OK ENGINE_FEED V=1 POLLING=1 MOCK=1 MOST=1\n", rejected));
    assert(!ga::feed::parse("OK ENGINE_FEED V=2 POLLING=1 MOCK=0 MOST=1\n", rejected));
    return 0;
}
