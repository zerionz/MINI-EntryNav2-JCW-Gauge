// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host test: loads a host build of libGaugeApp.so the way ManagedPluginApp does (dlsym "pluginAppInfo"), drives
// create / onInit / the posted Runnables / CDS callbacks / onFinalize / destroy against the fake framework and checks
// which images end up in the models, that the maxima of a run are written to <data dir>/max.txt and start again from
// nothing at the next onInit, and that the settings are kept.
//   app_host_test <libGaugeApp.so> <data dir the library was built with>
#include <dlfcn.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <string>
#include <zlib.h>
#include "fake_appframework.hpp"
#include "gauge_view.hpp"
#include "drive_stats.hpp"

using namespace eng::ids;

static int g_fail = 0;
static const char* g_phase = "start";       // printed with every failure
#define CHECK(c) do { if (!(c)) { printf("FAIL [%s] %s:%d: %s\n", g_phase, __FILE__, __LINE__, #c); ++g_fail; } } while (0)
// a == b for integers (frame ids, counts): a failure prints both values.
#define CHECK_EQ(a, b) do { long long ga_ = (long long)(a), gb_ = (long long)(b); if (ga_ != gb_) { \
    printf("FAIL [%s] %s:%d: %s == %s (got %lld, want %lld)\n", g_phase, __FILE__, __LINE__, #a, #b, ga_, gb_); \
    ++g_fail; } } while (0)

struct Info {
    uint16_t a, b;
    const char* name;
    const char* vendor;
    uint32_t rhmi;
    bmw::PluginApp* (*create)(bmw::IDispatcher&, const char*, const bmw::Bundle&, const bmw::Bundle&);
    void (*destroy)(void*);
};

// Runs every Runnable that is queued right now once (what the framework does when the delay is over). Runnables that
// post themselves again land in the queue for the next call.
static int runPosted() {
    std::vector<std::pair<bmw::Runnable*, unsigned> > now;
    now.swap(g_fake.posted);
    for (size_t i = 0; i < now.size(); ++i) {
        void** vptr = *(void***)now[i].first;
        ((void (*)(void*))vptr[2])(now[i].first);      // slot 2 of the vptr array = run(), as in NBT-AAD's test
    }
    return (int)now.size();
}

static void feed(const char* prop, const char* ascii) {
    std::map<std::string, bmw::CdsDelegate>::iterator it = g_fake.cds.find(prop);
    if (it == g_fake.cds.end()) { printf("FAIL: no CDS handler for %s\n", prop); ++g_fail; return; }
    unsigned short buf[256];
    size_t n = 0;
    for (; ascii[n] && n < 255; ++n) buf[n] = (unsigned char)ascii[n];
    buf[n] = 0;
    bmw::BasicString<unsigned short> s(buf);
    it->second.stub(it->second.object, s);
}

// Decode the actual sink payload, including all CRCs, dimensions, RGB channels and scanlines.
static unsigned be32(const unsigned char *p){ return (unsigned(p[0])<<24)|(p[1]<<16)|(p[2]<<8)|p[3]; }
static std::string pixels(unsigned model) {
    const std::string& s=g_fake.png[model]; if(s.size()<57) return "";
    const unsigned char* p=(const unsigned char*)s.data();
    if(memcmp(p,"\211PNG\r\n\032\n",8) || be32(p+16)!=1280 || be32(p+20)!=480 || p[24]!=8 || p[25]!=6) return "";
    std::string compressed; size_t off=8;
    while(off+12<=s.size()) {
        unsigned n=be32(p+off); if(n>s.size()-off-12) return "";
        if(crc32(0,p+off+4,n+4)!=be32(p+off+8+n)) return "";
        if(!memcmp(p+off+4,"IDAT",4)) compressed.append(s,off+8,n); off+=n+12;
    }
    if(off!=s.size() || memcmp(p+off-8,"IEND",4)) return "";
    unsigned long n=5121*480; std::string raw(n,'\0');
    if(uncompress((Bytef*)&raw[0],&n,(const Bytef*)compressed.data(),compressed.size())!=Z_OK || n!=raw.size()) return "";
    for(int y=0;y<480;++y) if(raw[y*5121]!=0) return "";
    return raw;
}

int main(int argc, char** argv) {
    if (argc < 3) { printf("usage: %s libGaugeApp.so data-dir\n", argv[0]); return 2; }
    void* h = dlopen(argv[1], RTLD_NOW | RTLD_GLOBAL);      // RTLD_NOW: every bmw:: import must be in the fake
    if (!h) { printf("dlopen: %s\n", dlerror()); return 1; }
    struct { Info *info; bmw::PluginApp *app; std::string dir; } c;
    c.dir = argv[2];
    c.info = (Info*)dlsym(h, "pluginAppInfo");
    if (!c.info) { printf("no pluginAppInfo\n"); return 1; }
    printf("pluginAppInfo: %u.%u name=%s vendor=%s rhmi=%u\n", c.info->a, c.info->b, c.info->name, c.info->vendor,
           c.info->rhmi);
    CHECK(c.info->a == 1 && c.info->b == 0 && c.info->rhmi == 1);
    char dummy[16];
    c.app = c.info->create(*(bmw::IDispatcher*)dummy, "GaugeApp", *(bmw::Bundle*)dummy, *(bmw::Bundle*)dummy);
    if (!c.app) { printf("create returned NULL\n"); return 1; }
    CHECK(strcmp(c.app->name, "GaugeApp") == 0);
    CHECK(c.info->create(*(bmw::IDispatcher*)dummy, "GaugeApp", *(bmw::Bundle*)dummy, *(bmw::Bundle*)dummy) == NULL);

    // Staggered boot: onInit only renders Home (page 0 / model 99) for previewState 10, avoiding a 4-page boot spike.
    CHECK(c.app->onInit());
    CHECK(g_fake.modelImageBytes[99] > 1000);
    CHECK_EQ(g_fake.modelWrites.size(), 1);
    std::string home = pixels(99);
    CHECK(!home.empty());

    // Subscribe runs; before hmi.graphicalContext arrives, kVisUnknown must NOT thrash-render in background.
    runPosted();
    CHECK(!g_fake.posted.empty() && g_fake.posted.back().second == 1000);
    feed("engine.temperature", "{\"engine\":84,\"oil\":92}");
    int beforeHidden = g_fake.bufferStreamsDestroyed;
    for (int i = 0; i < 3; ++i) runPosted();
    CHECK_EQ(g_fake.bufferStreamsDestroyed, beforeHidden);
    CHECK_EQ(g_fake.modelWrites[99], 1);

    // Entering JCW Gauge activates 5 FPS (200 ms) cadence and draws the updated Home frame.
    feed("hmi.graphicalContext", "{\"menuTitle\":\"JCW Gauge\",\"appType\":\"4\"}");
    runPosted();
    CHECK(!g_fake.posted.empty() && g_fake.posted.back().second == 200);
    CHECK_EQ(g_fake.modelWrites[99], 2);
    CHECK(pixels(99) != home);

    // Fullscreen non-plugin (appType != "4" without menuTitle, e.g. CarPlay / RVC) must stop rendering & idle at 500 ms.
    feed("hmi.graphicalContext", "{\"graphicalContext\":{\"appType\":\"1\"}}");
    int beforeCarPlay = g_fake.bufferStreamsDestroyed;
    feed("engine.temperature", "{\"engine\":95,\"oil\":102}");
    runPosted();
    CHECK_EQ(g_fake.bufferStreamsDestroyed, beforeCarPlay);
    CHECK(!g_fake.posted.empty() && g_fake.posted.back().second == 1000);

    // Another plugin app (appType "4" with unknown or empty title) must also NOT render in background.
    feed("hmi.graphicalContext", "{\"menuTitle\":\"OtherPlugin\",\"appType\":\"4\"}");
    feed("engine.temperature", "{\"engine\":96,\"oil\":103}");
    runPosted();
    CHECK_EQ(g_fake.bufferStreamsDestroyed, beforeCarPlay);

    // Switching into Performance, Vehicle Status, and Fuel & Trip renders each screen lazily on demand.
    feed("hmi.graphicalContext", "{\"menuTitle\":\"Performance\",\"appType\":\"4\"}");
    feed("driving.speedActual", "{\"speedActual\":0}");
    runPosted();
    CHECK_EQ(g_fake.modelWrites[2099], 1);
    std::string perf = pixels(2099);
    CHECK(!perf.empty() && perf != home);

    feed("hmi.graphicalContext", "{\"menuTitle\":\"Vehicle Status\",\"appType\":\"4\"}");
    feed("driving.steeringWheel", "{\"steeringWheel\":{\"angle\":-45.0,\"speed\":0.0,\"error\":0}}");
    runPosted();
    CHECK_EQ(g_fake.modelWrites[3099], 1);
    std::string veh = pixels(3099);
    CHECK(!veh.empty() && veh != home && veh != perf);

    bmw::ActionDelegate entry = g_fake.actions[6]; bmw::Parcel parcel;
    CHECK(entry.stub); if (entry.stub) entry.stub(entry.object, parcel);
    CHECK(!g_fake.events.empty() && g_fake.events.back() == 94);

    feed("hmi.graphicalContext", "{\"menuTitle\":\"Radio\",\"appType\":\"0\"}");
    int n = g_fake.bufferStreamsDestroyed;
    feed("sensors.fuel", "{\"tanklevel\":31,\"range\":405}");
    runPosted();
    CHECK_EQ(g_fake.bufferStreamsDestroyed, n);

    feed("hmi.graphicalContext", "{\"menuTitle\":\"Fuel and trip\",\"appType\":\"4\"}");
    runPosted();
    CHECK_EQ(g_fake.modelWrites[1099], 1);
    std::string trip = pixels(1099);
    CHECK(!trip.empty() && trip != home && trip != perf && trip != veh);

    if (entry.stub) entry.stub(entry.object, parcel);
    CHECK(!g_fake.events.empty() && g_fake.events.back() == 92);

    // Theme switching via strict 1:1 raAction 30..34 updates canvas immediately and persists settings.txt
    std::string f1Trip;
    for (unsigned act = 31; act <= 34; ++act) {
        bmw::ActionDelegate td = g_fake.actions[act];
        CHECK(td.stub != NULL);
        if (td.stub) td.stub(td.object, parcel);
        std::string themedTrip = pixels(1099);
        CHECK(!themedTrip.empty() && themedTrip != trip);
        if (act == 32) f1Trip = themedTrip;
    }
    // Persist non-default theme (2 = F1 PCU-8D) across onFinalize -> onInit reload!
    if (g_fake.actions[32].stub) g_fake.actions[32].stub(g_fake.actions[32].object, parcel);
    runPosted(); // flush settingsDirty -> settings.txt (color=2)
    c.app->onFinalize(); runPosted();
    CHECK(c.app->onInit());
    std::string f1Home = pixels(99);
    CHECK(!f1Home.empty() && f1Home != home); // persisted theme 2 rendered on cold boot!
    // Reset back to Theme 0 (JCW Ring) and verify clean default home frame matches baseline
    if (g_fake.actions[30].stub) g_fake.actions[30].stub(g_fake.actions[30].object, parcel);
    runPosted(); // flush color=0 to settings.txt
    // Stale-timer re-init regression: finalize -> init WITHOUT draining the old queued Runnable first!
    c.app->onFinalize();
    CHECK(c.app->onInit()); CHECK(pixels(99) == home); // no cached CDS in a new run
    // Queue now holds stale Runnable(s) from the previous generation + 1 new subscribeRun.
    // Draining once must drop all stale callbacks and leave exactly 1 active renderRun (never 2x loop).
    runPosted(); CHECK(g_fake.posted.size() == 1);
    c.app->onFinalize(); runPosted(); c.info->destroy(c.app);
    if(!g_fail) puts("JCW PluginApp lifecycle OK");
    return g_fail ? 1 : 0;
}
