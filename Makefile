# Builds BattSkyra.exe with MinGW-w64 (MSYS2 MINGW64/UCRT64 shell, or any mingw g++ on PATH).
CXX      ?= g++
WINDRES  ?= windres
CXXFLAGS ?= -std=c++17 -Os -Wall -Wno-missing-field-initializers -ffunction-sections -fdata-sections \
            -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00
LDFLAGS  ?= -municode -mwindows -static -s -Wl,--gc-sections
NEWLIBS := -loleaut32 -lwinhttp -lcrypt32 -luuid -lshell32 -lshcore -lshlwapi -lgdiplus -lcomdlg32 -ldwmapi
LIBS     := -lws2_32 -lbcrypt -lversion -lbluetoothapis -lhid -lsetupapi -lcfgmgr32 -lole32 -lcomctl32 -lgdi32 -lruntimeobject $(NEWLIBS)

SRC := $(wildcard src/*.cpp) $(wildcard src/drivers/*.cpp)
OBJ := $(patsubst src/%.cpp,build/%.o,$(SRC)) build/app_res.o

BattSkyra.exe: $(OBJ)
	$(CXX) $(LDFLAGS) $^ -o $@ $(LIBS)

build/%.o: src/%.cpp $(wildcard src/*.h src/drivers/*.h)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -municode -c $< -o $@

build/app_res.o: res/app.rc res/app.manifest res/app.ico res/mark.png $(wildcard res/locales/*.json)
	@mkdir -p build
	$(WINDRES) -i $< -o $@

clean:
	rm -rf build BattSkyra.exe

test: build/app_res.o
	@mkdir -p build
	$(CXX) $(CXXFLAGS) tests/i18n_test.cpp src/i18n.cpp build/app_res.o -o build/i18n_test.exe
	./build/i18n_test.exe
	$(CXX) $(CXXFLAGS) -DUNICODE tests/display_state_test.cpp src/app_settings.cpp src/environment.cpp src/i18n.cpp build/app_res.o -o build/display_state_test.exe -lcomctl32 -lgdi32 $(NEWLIBS) -lole32
	./build/display_state_test.exe
	$(CXX) $(CXXFLAGS) -DUNICODE tests/slider_paint_test.cpp src/widget.cpp src/color_picker.cpp src/environment.cpp src/location_service.cpp src/i18n.cpp build/app_res.o -o build/slider_paint_test.exe $(NEWLIBS) -lgdi32 -lcomctl32 -lole32
	./build/slider_paint_test.exe
	$(CXX) $(CXXFLAGS) tests/environment_test.cpp src/environment.cpp src/app_settings.cpp src/i18n.cpp build/app_res.o -o build/environment_test.exe -lwinhttp -lcrypt32 -lole32 -luuid -lshell32
	./build/environment_test.exe
	$(CXX) $(CXXFLAGS) -DUNICODE tests/widget_render_test.cpp src/widget.cpp src/i18n.cpp build/app_res.o -o build/widget_render_test.exe -lcomctl32 -lgdi32 -lgdiplus
	./build/widget_render_test.exe
	$(CXX) $(CXXFLAGS) tests/keyboard_driver_test.cpp src/drivers/keyboards.cpp src/i18n.cpp build/app_res.o -o build/keyboard_driver_test.exe
	./build/keyboard_driver_test.exe
	$(CXX) -std=c++17 -O2 -Wall tests/rapoo_protocol_test.cpp src/i18n.cpp build/app_res.o -o build/rapoo_protocol_test.exe
	./build/rapoo_protocol_test.exe
	$(CXX) $(CXXFLAGS) tests/rapoo_driver_test.cpp src/drivers/rapoo.cpp src/i18n.cpp build/app_res.o -o build/rapoo_driver_test.exe
	./build/rapoo_driver_test.exe

	$(CXX) $(CXXFLAGS) tests/wlmouse_driver_test.cpp src/drivers/wlmouse.cpp -o build/wlmouse_driver_test.exe
	./build/wlmouse_driver_test.exe

	$(CXX) $(CXXFLAGS) tests/cidoo_driver_test.cpp src/drivers/cidoo.cpp -o build/cidoo_driver_test.exe
	./build/cidoo_driver_test.exe

	$(CXX) $(CXXFLAGS) tests/sennheiser_driver_test.cpp src/drivers/sennheiser.cpp -o build/sennheiser_driver_test.exe
	./build/sennheiser_driver_test.exe

	$(CXX) $(CXXFLAGS) tests/ferloom_driver_test.cpp src/drivers/ferloom_hid.cpp -o build/ferloom_driver_test.exe
	./build/ferloom_driver_test.exe
	$(CXX) $(CXXFLAGS) tests/ferloom_gatt_test.cpp -Wl,--gc-sections -o build/ferloom_gatt_test.exe -lole32 -lruntimeobject -luuid -lws2_32 -lsetupapi
	./build/ferloom_gatt_test.exe

.PHONY: clean test

.PHONY: smoke check quick-test
# In CI run the entire suite; allow a quick offline smoke run on developer PCs.
ifeq ($(GITHUB_ACTIONS),true)
smoke: check
else
smoke: quick-test
endif
check: quick-test
	$(MAKE) test
	$(MAKE) -j4 -f tests/upstream-drivers.mk upstream-driver-tests
quick-test: BattSkyra.exe
	$(CXX) $(CXXFLAGS) tests/update_test.cpp build/update_download.o build/app_settings.o build/environment.o build/i18n.o build/app_res.o -o build/update_test.exe $(LIBS)
	./build/update_test.exe
	$(CXX) $(CXXFLAGS) -DUNICODE tests/update_window_test.cpp build/update_download.o build/app_settings.o build/environment.o build/i18n.o build/app_res.o -o build/update_window_test.exe $(LIBS)
	./build/update_window_test.exe
	$(CXX) $(CXXFLAGS) tests/refresh_test.cpp build/i18n.o build/app_res.o -o build/refresh_test.exe $(LIBS)
	./build/refresh_test.exe
	$(CXX) $(CXXFLAGS) tests/lockscreen_restore_test.cpp -o build/lockscreen_restore_test.exe $(LIBS)
	./build/lockscreen_restore_test.exe
	$(CXX) $(CXXFLAGS) tests/headsetcontrol_test.cpp -o build/headsetcontrol_test.exe -lbcrypt
	./build/headsetcontrol_test.exe
	$(CXX) $(CXXFLAGS) -DUNICODE tests/widget_preview.cpp build/i18n.o build/app_res.o -o build/card_preview.exe $(LIBS)
	./build/card_preview.exe
	$(CXX) $(CXXFLAGS) tests/environment_test.cpp build/environment.o build/app_settings.o build/i18n.o build/app_res.o -o build/environment_test.exe $(LIBS)
	./build/environment_test.exe
	$(CXX) $(CXXFLAGS) -DUNICODE tests/display_state_test.cpp build/environment.o build/app_settings.o build/i18n.o build/app_res.o -Wl,--gc-sections -o build/display_state_test.exe $(LIBS)
	./build/display_state_test.exe
	$(CXX) $(CXXFLAGS) -DUNICODE tests/slider_paint_test.cpp build/widget.o build/color_picker.o build/environment.o build/location_service.o build/i18n.o build/app_res.o -o build/slider_paint_test.exe $(LIBS)
	./build/slider_paint_test.exe
	$(CXX) $(CXXFLAGS) -DUNICODE tests/widget_render_test.cpp build/widget.o build/i18n.o build/app_res.o -o build/widget_render_test.exe $(LIBS)
	./build/widget_render_test.exe
