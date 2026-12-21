# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Host tests (Linux g++). From the project root: `make check`.
#   test_cds_values   parsing, derived values, maxima and image selection (src/cds_values.hpp, src/gauge_view.hpp)
#   check_abi.sh      every bmw:: import of the plugin is exported by the cars' libraries in ../lib (when there)
#   install_test.sh   toolchain/pack.sh + package/install.sh / uninstall.sh on a fake root, as QNX and as Linux
#   app_host_test     host build of the plugin (src/*.cpp), loaded with dlopen against fake_appframework.cpp; run on the
#                     NBT Evo build and on the EntryNav2 build (-DGAUGE_ENTRYNAV2), each with its data folder moved
#                     into build/; for EntryNav2 also the log and the crash guard (the 4th start without uptime is
#                     refused)
OUT := build
CXX ?= g++
WARN := -Wall -Wextra
NBT_DATA := $(abspath $(OUT))/nbt-data
EN2_DATA := $(abspath $(OUT))/entrynav2-data
PLUGIN_SRC := $(addprefix ../src/,engine_data.cpp cds.cpp render.cpp jcw_draw.cpp jcw_themes.cpp frames.cpp storage.cpp log.cpp)
SRC := $(PLUGIN_SRC) $(wildcard ../src/*.hpp) ../res/jcw-native/atlas.inc ../res/jcw-native/race_atlas.inc

ifeq ($(shell uname -s),Darwin)
HOST_SO_FLAGS := -Wl,-undefined,dynamic_lookup
endif

.PHONY: check clean
check: $(OUT)/test_jcw_snapshot $(OUT)/test_jcw_stats $(OUT)/test_cds_values $(OUT)/test_engine_feed $(OUT)/app_host_test $(OUT)/libGaugeApp.so $(OUT)/libGaugeApp-entrynav2.so
	$(OUT)/test_engine_feed
	$(OUT)/test_jcw_snapshot
	$(OUT)/test_jcw_stats
	$(OUT)/test_cds_values
	sh check_abi.sh $(OUT)/libGaugeApp-entrynav2.so ../lib/Entry_Evo_libs ../lib/NBT_evo_libs
	cd .. && sh tests/install_test.sh tests/$(OUT)/install
	rm -rf $(NBT_DATA)
	$(OUT)/app_host_test $(OUT)/libGaugeApp.so $(NBT_DATA)
	rm -rf $(EN2_DATA)
	$(OUT)/app_host_test $(OUT)/libGaugeApp-entrynav2.so $(EN2_DATA)
	test -s $(EN2_DATA)/gauge-app.log
	grep -q "images written" $(EN2_DATA)/gauge-app.log
	rm -f $(EN2_DATA)/max.txt
	$(OUT)/app_host_test $(OUT)/libGaugeApp-entrynav2.so $(EN2_DATA) > /dev/null
	rm -f $(EN2_DATA)/max.txt
	$(OUT)/app_host_test $(OUT)/libGaugeApp-entrynav2.so $(EN2_DATA) > /dev/null
	rm -f $(EN2_DATA)/max.txt
	! $(OUT)/app_host_test $(OUT)/libGaugeApp-entrynav2.so $(EN2_DATA) > /dev/null
	grep -q "crash guard: the HMI restarted 3 times" $(EN2_DATA)/gauge-app.log
	@echo "entrynav2 crash guard OK"

$(OUT):
	mkdir -p $(OUT)

# The app is C++98 (QNX SDP 6.5 / GCC 4.4); keep the host build in the same dialect.
$(OUT)/test_jcw_snapshot: test_jcw_snapshot.cpp ../src/render.cpp $(wildcard ../src/*.hpp) | $(OUT)
	$(CXX) -std=gnu++98 $(WARN) -I../src -o $@ test_jcw_snapshot.cpp ../src/render.cpp -lz -lpthread

$(OUT)/test_jcw_stats: test_jcw_stats.cpp $(wildcard ../src/*.hpp) | $(OUT)
	$(CXX) -std=gnu++98 $(WARN) -I../src -o $@ $<

$(OUT)/test_engine_feed: test_engine_feed.cpp ../src/engine_feed.hpp ../src/jcw_draw.hpp | $(OUT)
	$(CXX) -std=gnu++98 $(WARN) -I../src -o $@ $<

$(OUT)/test_cds_values: test_cds_values.cpp $(wildcard ../src/*.hpp) | $(OUT)
	$(CXX) -std=gnu++98 $(WARN) -I../src -o $@ test_cds_values.cpp

$(OUT)/libGaugeApp.so: $(SRC) | $(OUT)
	$(CXX) -std=gnu++98 $(WARN) -fPIC -shared -I../src -DGAUGE_DATA_DIR='"$(NBT_DATA)"' -DGAUGE_PLUGIN_DIR='"$(NBT_DATA)"' \
	    $(HOST_SO_FLAGS) -o $@ $(PLUGIN_SRC) -ldl -lpthread -lz

$(OUT)/libGaugeApp-entrynav2.so: $(SRC) | $(OUT)
	$(CXX) -std=gnu++98 $(WARN) -fPIC -shared -I../src -DGAUGE_ENTRYNAV2 -DGAUGE_DATA_DIR='"$(EN2_DATA)"' \
	    -DGAUGE_PLUGIN_DIR='"$(EN2_DATA)"' \
	    $(HOST_SO_FLAGS) -o $@ $(PLUGIN_SRC) -ldl -lpthread -lz

# -rdynamic: the library looks up bmw::Runnable's vtable with dlsym(RTLD_DEFAULT) and needs the fake's symbols.
$(OUT)/app_host_test: app_host_test.cpp fake_appframework.cpp fake_appframework.hpp ../src/gauge_view.hpp \
                      ../src/gauge_ids.hpp ../src/drive_stats.hpp | $(OUT)
	$(CXX) -std=gnu++11 $(WARN) -rdynamic -I../src -o $@ app_host_test.cpp fake_appframework.cpp -ldl -lz

clean:
	rm -rf $(OUT)
