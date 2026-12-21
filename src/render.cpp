// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// JCW: one complete PNG for the selected raImageModel, no frame packs.
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "app.hpp"
#include "jcw_draw.hpp"
#include "jcw_png.hpp"
#include "engine_feed.hpp"

namespace ga {
namespace {
// On-demand RGBA + PNG + zlib buffers (~5.2 MB total): allocated only when actively drawing,
// freed immediately when hidden behind CarPlay/RVC/menus so idle RAM overhead is 0 KB.
unsigned char* rgb = NULL;
unsigned char* png = NULL;
bool buffersHeld = false;
jcw::Encoder g_encoder;
jcw::View shown[5]; bool valid[5]; int shownTheme[5];
long lastMotion;
long lastDrawMs[5];
feed::Data engineData;
long feedAtMs = -1;
bool feedWanted = false, feedReleasePending = false, feedStop = false, feedStarted = false;
pthread_t feedThreadId;
pthread_mutex_t feedMutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t feedCond = PTHREAD_COND_INITIALIZER;
long lastFallbackMs;
long lastWarmupMs;
double brakePeakFrac;
pthread_mutex_t drawMutex = PTHREAD_MUTEX_INITIALIZER;

void* feedThreadMain(void*) {
    for (;;) {
        pthread_mutex_lock(&feedMutex);
        while (!feedWanted && !feedReleasePending && !feedStop)
            pthread_cond_wait(&feedCond, &feedMutex);
        bool stop = feedStop, release = feedReleasePending;
        feedReleasePending = false;
        pthread_mutex_unlock(&feedMutex);
        if (release || stop) {
            char response[64];
            feed::request("RELEASE_ENGINE_FEED\n", response, sizeof response, 1500);
            if (stop) break;
            continue;
        }
        char response[2048]; feed::Data received;
        bool ok = feed::request("GET_ENGINE_FEED\n", response, sizeof response, 1500) &&
                  feed::parse(response, received);
        pthread_mutex_lock(&feedMutex);
        if (feedWanted && !feedStop && ok) {
            engineData = received;
            feedAtMs = monoMs();
        } else {
            engineData = feed::Data(); feedAtMs = -1;
            if (!feedWanted) feedReleasePending = true;
        }
        pthread_mutex_unlock(&feedMutex);
        usleep(500000);
    }
    return NULL;
}

void feedSetWanted(bool wanted) {
    pthread_mutex_lock(&feedMutex);
    if (wanted && !feedStarted) {
        feedStop = false;
        if (pthread_create(&feedThreadId, NULL, &feedThreadMain, NULL) == 0) feedStarted = true;
    }
    if (feedWanted && !wanted) {
        feedReleasePending = true;
        engineData = feed::Data(); feedAtMs = -1;
    }
    feedWanted = wanted && feedStarted;
    pthread_cond_signal(&feedCond);
    pthread_mutex_unlock(&feedMutex);
}

void feedShutdown() {
    pthread_mutex_lock(&feedMutex);
    bool join = feedStarted;
    feedStop = true; feedWanted = false; feedReleasePending = join;
    engineData = feed::Data(); feedAtMs = -1;
    pthread_cond_signal(&feedCond);
    pthread_mutex_unlock(&feedMutex);
    if (join) pthread_join(feedThreadId, NULL);
    pthread_mutex_lock(&feedMutex);
    feedStarted = false; feedStop = false; feedReleasePending = false;
    pthread_mutex_unlock(&feedMutex);
}

bool ensureBuffersLocked() {
    if (!rgb) rgb = static_cast<unsigned char*>(malloc(jcw::row * jcw::height));
    if (!png) png = static_cast<unsigned char*>(malloc(jcw::maxPng));
    if (!rgb || !png) {
        free(rgb); rgb = NULL;
        free(png); png = NULL;
        return false;
    }
    buffersHeld = true;
    return true;
}

void releaseBuffersLocked() {
    jcw::releaseCache();
    g_encoder.release();
    if (rgb) { free(rgb); rgb = NULL; }
    if (png) { free(png); png = NULL; }
    buffersHeld = false;
}
void field(jcw::View& v,int i,bool ok,double x) { if(ok) { v.ok[i]=true; v.v[i]=x; } }

double snap(double x, double step) {
    if (step <= 0.0) return x == 0.0 ? 0.0 : x;
    double q = x / step;
    double r = q >= 0.0 ? floor(q + 0.5) : -floor(-q + 0.5);
    double out = r * step;
    return out == 0.0 ? 0.0 : out; // normalize -0.0 -> +0.0 for deterministic memcmp dirty-diff
}

double fieldStep(int i) {
    switch (i) {
    case 0: case 1: case 14: case 15: return 1.0;       // coolant / oil (integer display)
    case 2: case 16: return 1.0;                        // pedal %
    case 3: case 17: return 0.01;                       // brake fraction 0..1
    case 4: case 5: case 36: case 43: return 1.0;       // discrete enums / gear
    case 6: case 7: case 18: case 19: return 1.0;       // torque Nm / power kW (integer display)
    case 8: case 9: case 10: case 11: case 12: case 13: return 0.01; // G-meter 0.01g
    case 21: case 28: case 42: return 1.0;              // range / speed / battery %
    case 29: return 0.05;                               // live timer
    case 30: case 31: case 32: case 33: case 34: case 35: return 0.01; // recorded perf times/dist
    case 38: return 0.5;                                // steering angle
    case 46: case 47: return 10.0;                      // engine RPM (suppress idle ±4 rpm jitter)
    default: return 0.1;                                // fuel, trip, averages, ambient temps
    }
}

void quantizeView(jcw::View& q, const jcw::View& v) {
    memset(&q, 0, sizeof(q));
    for (int i = 0; i < 48; ++i) {
        if (v.ok[i]) {
            q.ok[i] = true;
            q.v[i] = snap(v.v[i], fieldStep(i));
        }
    }
    for (int i = 0; i < 30; ++i) {
        if (v.historyOk[i]) {
            q.historyOk[i] = true;
            q.history[i] = snap(v.history[i], 0.1);
        }
    }
    for (int i = 0; i < jcw::kEngineSignalCount; ++i) {
        if (v.engineOk[i]) {
            q.engineOk[i] = true;
            q.engine[i] = snap(v.engine[i], i == jcw::kLambda ? 0.001 : 0.1);
        }
    }
}

// driving.brakeContact on EntryNav2 F56/F40 is a coarse switch/contact byte (0=off, light press jumps to 16/20/23;
// 32 seen transiently). Scale stationary contact against >=100 so a light tap does not slam the arc near full;
// while moving, modulate active braking smoothly with real longitudinal deceleration (0.08 floor, 0.85g = full).
double brakeFraction(const eng::Metrics& m, double brakeFull, long now) {
    if (!m.hasBrake || m.brake <= 0) return 0.0;
    const double rawFull = brakeFull > 100.0 ? brakeFull : 100.0;
    double rawFrac = m.brake / rawFull;
    if (rawFrac > 1.0) rawFrac = 1.0;
    const bool hasLonNow = m.hasLon || (m.hasLonFromSpeed && now - m.speedAtMs <= 2000);
    const bool moving = m.hasSpeed && m.speed >= 3.0;
    if (moving && hasLonNow) {
        double decel = -m.lonG();
        if (decel < 0.0) decel = 0.0;
        double gFrac = 0.08 + 0.92 * (decel >= 0.85 ? 1.0 : decel / 0.85);
        return (m.brake > 32.0 && rawFrac > gFrac) ? rawFrac : gFrac;
    }
    return rawFrac;
}

void snapshot(jcw::View& v, int page, int theme, long now) {
    const AppState& g=g_state;
    const eng::Metrics& m=g.metrics;
    if(page==0) {
        const double bf=brakeFraction(m,g.brakeFull,now);
        if(m.hasBrake && bf>brakePeakFrac) brakePeakFrac=bf;
        const double kw=0.73549875; // Maxima::power and Metrics::power are metric horsepower
        field(v,0,m.hasCoolant,m.coolant); field(v,1,m.hasOil,m.oil);
        field(v,2,m.hasPedal,m.pedal); field(v,3,m.hasBrake,bf);
        field(v,4,m.hasGear && m.gear>=1 && m.gear<=12,m.gear);
        field(v,5,m.hasShift && m.shift<=2,m.shift);
        field(v,6,m.hasTorque,m.torque); field(v,7,m.hasPower(),m.power()*kw);
        field(v,8,m.hasLatG(),m.latG());
        field(v,9,m.hasLon || (m.hasLonFromSpeed && now-m.speedAtMs<=2000),m.lonG());
        const int dir[]={eng::kGBrake,eng::kGLeft,eng::kGAccel,eng::kGRight};
        for(int i=0;i<4;++i) field(v,10+i,g.gmax.has[dir[i]],g.gmax.v[dir[i]]);
        const eng::Maxima& mx=g.maxima;
        field(v,14,mx.has[eng::kGCoolant],mx.v[eng::kGCoolant]);
        field(v,15,mx.has[eng::kGOil],mx.v[eng::kGOil]);
        field(v,16,g.pedalPeak>=0,g.pedalPeak); field(v,17,g.hasBrakePeak && brakePeakFrac>0,brakePeakFrac);
        field(v,18,mx.has[eng::kGTorque],mx.v[eng::kGTorque]);
        field(v,19,mx.has[eng::kGPower],mx.v[eng::kGPower]*kw);
        field(v,46,m.hasRpm,m.rpm);
        field(v,47,g.rpmPeak>0,g.rpmPeak);
        // Motorsport themes (1..3) also surface already-subscribed real CDS metrics on P0;
        // JCW Ring (theme 0) omits them so its dirty-diff cadence stays untouched.
        if(theme > 0) {
            const eng::Trip& t=g.trip;
            bool fuel=g.cal.factor>0 && t.hasCounter && m.hasConsumption;
            double litres=t.litres(g.cal.factor), rate=0;
            bool hasRate=fuel && t.litresPerHour(now,g.cal.factor,&rate);
            bool moving=m.hasSpeed && m.speed>=3;
            field(v,20,m.hasFuel,m.fuel);
            field(v,21,m.hasRange,m.range);
            field(v,22,fuel && t.km>=0.5, t.km>0 ? litres*100/t.km : 0);
            field(v,24,hasRate && moving,moving ? rate*100/m.speed : 0);
            field(v,25,hasRate && m.hasSpeed && !moving,rate);
            field(v,28,m.hasSpeed,m.speed);
            field(v,38,m.hasSteer,m.steer);
            field(v,42,m.hasBattery,m.battery);
            field(v,43,m.hasEngineStatus,m.engineStatus);
        }
    } else if(page==1) {
        const eng::Trip& t=g.trip;
        bool fuel=g.cal.factor>0 && t.hasCounter && m.hasConsumption;
        double litres=t.litres(g.cal.factor), rate=0;
        bool hasRate=fuel && t.litresPerHour(now,g.cal.factor,&rate);
        field(v,20,m.hasFuel,m.fuel); field(v,21,m.hasRange,m.range);
        field(v,22,fuel && t.km>=0.5, t.km>0 ? litres*100/t.km : 0);
        field(v,23,fuel,litres);
        bool moving=m.hasSpeed && m.speed>=3;
        field(v,24,hasRate && moving,moving ? rate*100/m.speed : 0);
        field(v,25,hasRate && m.hasSpeed && !moving,rate);
        field(v,26,t.hasSpeed || t.km>0,t.km);
        field(v,27,t.hasSpeed || t.hasCounter || t.km>0,t.minutes(now));
        field(v,28,m.hasSpeed,m.speed);
        for(int i=0;i<t.barCount;++i) {
            int j=30-t.barCount+i;
            if(t.bars[i]>=0) { v.historyOk[j]=true; v.history[j]=t.bars[i]; }
        }
    } else if(page==2) {
        const eng::Perf& p=g.perf;
        field(v,28,m.hasSpeed,m.speed);
        field(v,29,p.run && !p.done100,p.elapsed(now)/1000.0);
        field(v,30,p.r0100>=0,p.r0100/1000.0); field(v,31,p.best0100>=0,p.best0100/1000.0);
        field(v,32,p.r60100>=0,p.r60100/1000.0); field(v,33,p.r80120>=0,p.r80120/1000.0);
        field(v,34,p.rBrake>=0,p.rBrake); field(v,35,p.rQuarter>=0,p.rQuarter/1000.0);
        field(v,36,p.hasPrev,p.run && p.done100 ? eng::kPerfStop : p.status());
    } else if (page == 3) {
        field(v,38,m.hasSteer,m.steer);
        field(v,39,m.hasTempExt,m.tempExt);
        field(v,40,m.hasTempInt,m.tempInt);
        field(v,41,m.hasEvaporator,m.evaporator);
        field(v,42,m.hasBattery,m.battery);
        field(v,43,m.hasEngineStatus,m.engineStatus);
        field(v,44,m.hasAvgConsumption,m.avgConsumption);
        field(v,45,m.hasAvgSpeed,m.avgSpeed);
    }
    // Motorsport themes (1..3) render hardware bezel LEDs (shift/temp/brake/fuel/batt) and WRC STAGE/ROAD
    // on secondary pages too; supply only the discrete/thresholded signals actually drawn by each theme's
    // shell so secondary pages never waste CPU redrawing on invisible 0.01g / 10 rpm jitter.
    if(theme > 0 && page != 0) {
        if (theme == 3) {
            // WRC secondary pages show STAGE/ROAD badge + gear only (no bezel LEDs).
            field(v,4,m.hasGear && m.gear>=1 && m.gear<=12,m.gear);
            if (!v.ok[28]) field(v,28,m.hasSpeed,m.speed >= 5.0 ? 10.0 : 0.0);
        } else {
            // GT4 (1) & F1 (2): bezel shift LEDs + warning LEDs only (aligned with exact jcw_themes.cpp thresholds).
            const double bf=brakeFraction(m,g.brakeFull,now);
            if (!v.ok[0]) field(v,0,m.hasCoolant,m.coolant >= 112.0 ? 115.0 : 90.0);
            if (!v.ok[1]) field(v,1,m.hasOil,m.oil >= 120.0 ? 125.0 : 95.0);
            if (!v.ok[2]) field(v,2,m.hasPedal,m.pedal >= 90.0 ? 95.0 : 0.0);
            if (!v.ok[3]) field(v,3,m.hasBrake,bf > 0.0 ? 1.0 : 0.0);
            if (!v.ok[5]) field(v,5,m.hasShift && m.shift<=2,m.shift);
            if (!v.ok[20]) field(v,20,m.hasFuel,m.fuel < 8.0 ? 5.0 : 20.0);
            if (!v.ok[42]) field(v,42,m.hasBattery,m.battery < 40.0 ? 30.0 : 80.0);
            if (!v.ok[43]) field(v,43,m.hasEngineStatus,m.engineStatus);
            // Quantize secondary-page RPM to 150 rpm (aligned with 14/15-LED bar step ~170 rpm).
            if (!v.ok[46]) field(v,46,m.hasRpm,snap(m.rpm, 150.0));
            if (theme == 1) {
                bool hasG = m.hasLatG() && (m.hasLon || (m.hasLonFromSpeed && now-m.speedAtMs<=2000));
                double gMag = hasG ? sqrt(m.latG()*m.latG() + m.lonG()*m.lonG()) : 0.0;
                if (!v.ok[8]) field(v,8,hasG,gMag >= 0.70 ? 0.8 : 0.0);
                if (!v.ok[9]) field(v,9,hasG,0.0);
            }
        }
    }
}
}

int renderScreen(const FrameSink& sink,int page,RenderMode mode) {
    if(page<0 || page>4) return 0;
    MutexLock serial(drawMutex);
    jcw::View v; memset(&v,0,sizeof(v));
    long now=monoMs();
    int theme=0;
    {
        MutexLock lock(g_dataMutex);
        theme = g_state.settings.color;
        if (theme < 0 || theme >= jcw::kThemeCount) theme = 0;
        snapshot(v,page,theme,now);
    }
    pthread_mutex_lock(&feedMutex);
    if (((theme == jcw::kThemeZJcw && page == 0) || page == 4) &&
        feedAtMs >= 0 && now - feedAtMs <= 2000) {
        for (int i = 0; i < jcw::kEngineSignalCount; ++i) {
            v.engineOk[i] = engineData.ok[i];
            v.engine[i] = engineData.value[i];
        }
    }
    pthread_mutex_unlock(&feedMutex);
    jcw::View q; quantizeView(q, v);
    // Include time for the G trail only while it is changing/fading, throttled to 400ms for fade-only ticks.
    bool motion=page==0 && (q.ok[8]!=shown[0].ok[8] || q.ok[9]!=shown[0].ok[9] ||
        q.v[8]!=shown[0].v[8] || q.v[9]!=shown[0].v[9]);
    if(motion) lastMotion=now;
    const long kFadeMs = 4000;
    const long kFadeStepMs = 400;
    bool fade=page==0 && theme==0 && lastMotion>=0 &&
        (now-lastMotion<=kFadeMs || lastDrawMs[0]-lastMotion<kFadeMs) && (now-lastDrawMs[0]>=kFadeStepMs);
    bool changed=!valid[page] || shownTheme[page]!=theme || memcmp(&q,&shown[page],sizeof(q))!=0;
    if(mode==kOnlyChanged && !changed && !fade) return 0;
    if(!ensureBuffersLocked()) return 0;
    jcw::View paint=v;
    field(paint,37,valid[page] || page!=0 || v.ok[8] || v.ok[9],now/1000.0);
    const int stateIds[]={10,15,16,17,21};
    jcw::drawTheme(theme,stateIds[page],paint,rgb);
    unsigned n=g_encoder.encode(rgb,png);
    if(!n || !sink.send(sink.ctx,99+1000*page,png,n)) return 0;
    shown[page]=q; shownTheme[page]=theme; valid[page]=true; lastDrawMs[page]=now; return 1;
}
void renderVisible(const FrameSink& sink) {
    int page;
    long subAtMs;
    int graphicSeen;
    {
        MutexLock lock(g_dataMutex);
        page = g_state.visible;
        subAtMs = g_state.subscribedAtMs;
        graphicSeen = g_state.seen[eng::kGraphic];
    }
    int theme;
    { MutexLock lock(g_dataMutex); theme = g_state.settings.color; }
    feedSetWanted((theme == jcw::kThemeZJcw && page == 0) || page == 4);
    if (page >= 0 && page <= 4) {
        renderScreen(sink, page, kOnlyChanged);
        return;
    }
    long now = monoMs();
    // Stagger one-time initial placeholder render for secondary pages (0..3) after boot settles,
    // so native hmiAction transitions never open a blank state without spiking boot CPU.
    if (subAtMs >= 0 && now - subAtMs >= 5000) {
        int nextInit = -1;
        {
            MutexLock serial(drawMutex);
            if (lastWarmupMs < 0 || now - lastWarmupMs >= 2000) {
                for (int p = 0; p < 5; ++p) {
                    if (!valid[p]) { nextInit = p; break; }
                }
                if (nextInit >= 0) lastWarmupMs = now;
            }
        }
        if (nextInit >= 0) {
            renderScreen(sink, nextInit, kEverything);
            // Release RGBA/PNG/zlib/3D caches immediately after hidden warmup so exiting keeps 0 KB extra RAM.
            { MutexLock serial(drawMutex); releaseBuffersLocked(); }
            return;
        }
    }
    // Hidden behind another screen (CarPlay, home menu, RVC, etc.): drop all ~7.6 MB render/3D/zlib buffers.
    if (page == kVisOther || page == kVisSomeApp) {
        MutexLock serial(drawMutex);
        if (buffersHeld) releaseBuffersLocked();
    }
    // Never render in background (kVisOther / kVisSomeApp). For kVisUnknown, only fall back to
    // 1 Hz page-0 updates if the car truly never emits hmi.graphicalContext after kGraphicFallbackMs.
    if (page == kVisUnknown && subAtMs >= 0 && graphicSeen == 0 && now - subAtMs >= kGraphicFallbackMs) {
        bool due = false;
        {
            MutexLock serial(drawMutex);
            if (lastFallbackMs < 0 || now - lastFallbackMs >= 1000) {
                lastFallbackMs = now;
                due = true;
            }
        }
        if (due) renderScreen(sink, 0, kOnlyChanged);
    }
}
void invalidateScreens(bool resetPeaks) {
    MutexLock lock(drawMutex);
    jcw::releaseCache();
    memset(valid,0,sizeof(valid));
    memset(shown,0,sizeof(shown));
    memset(shownTheme,0,sizeof(shownTheme));
    memset(lastDrawMs,0,sizeof(lastDrawMs));
    lastMotion=-1;
    lastFallbackMs=-1;
    lastWarmupMs=-1;
    pthread_mutex_lock(&feedMutex);
    engineData = feed::Data(); feedAtMs = -1;
    pthread_mutex_unlock(&feedMutex);
    if (resetPeaks) brakePeakFrac=0;
}
void releaseRenderer() {
    feedShutdown();
    MutexLock lock(drawMutex);
    releaseBuffersLocked();
}
int screenForTitle(const char* t) {
    const char* const names[][7]={{"JCW","JCW Gauge","运动仪表","JCW HOME","Sport Monitor","GAUGE APP","Home"},
        {"油耗与行程","JCW TRIP","Fuel and trip","Fuel & Trip","Trip","Spalanie i trasa",0},
        {"性能计时","JCW PERFORMANCE","Performance","Pomiary",0,0,0},
        {"车辆状态","JCW VEHICLE","Vehicle Status","Vehicle",0,0,0},
        {"Engine Details","JCW ENGINE DETAILS",0,0,0,0,0}};
    for(int i=0;i<5;++i) for(int j=0;j<7 && names[i][j];++j)
        if(!strcasecmp(t,names[i][j])) return i;
    return -1;
}
} // namespace ga
