get_filename_component(panel "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(PANEL_BOARD "jc3248w535" CACHE STRING "Matter dashboard board")
set(libraries "GFX Library for Arduino" "ArduinoJson" "DallasTemperature" "OneWire" "lvgl")
if(PANEL_BOARD STREQUAL "jc3248w535")
    set(board_definition BOARD_JC3248W535=1)
elseif(PANEL_BOARD STREQUAL "onx3248g035")
    list(APPEND libraries "Adafruit BusIO" "Adafruit CST8XX Library" "Adafruit PCF8574")
else()
    message(FATAL_ERROR "Unknown PANEL_BOARD: ${PANEL_BOARD}")
endif()
set(deps "${panel}/.pio/libdeps/${PANEL_BOARD}")
set(sources)
set(headers "${panel}/include" "${CMAKE_CURRENT_LIST_DIR}")
file(GLOB dashboard_sources "${panel}/src/*.cpp")
list(APPEND sources ${dashboard_sources} Lighting.cpp DnsCoreLock.cpp)

foreach(library IN LISTS libraries)
    set(root "${deps}/${library}")
    if(NOT EXISTS "${root}")
        message(FATAL_ERROR "Install the ${PANEL_BOARD} PlatformIO libraries before building: ${root}")
    endif()
    if(EXISTS "${root}/src")
        list(APPEND headers "${root}/src" "${root}")
        if(NOT library STREQUAL "ArduinoJson")
            file(GLOB_RECURSE library_sources "${root}/src/*.cpp" "${root}/src/*.c")
            list(APPEND sources ${library_sources})
        endif()
    else()
        list(APPEND headers "${root}")
        file(GLOB library_sources "${root}/*.cpp")
        list(APPEND sources ${library_sources})
    endif()
endforeach()

idf_component_register(SRCS ${sources} INCLUDE_DIRS ${headers}
                       PRIV_INCLUDE_DIRS "$ENV{IDF_PATH}/components/esp_lcd/interface"
                       REQUIRES arduino-esp32 esp_matter esp_matter_controller esp_lcd)
target_link_options(${COMPONENT_LIB} INTERFACE
    "-Wl,--wrap=dns_clear_cache" "-Wl,-u,__wrap_dns_clear_cache")
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    PANEL_MATTER_LIGHTING=1 ${board_definition} BOARD_HAS_PSRAM ARDUINO_USB_MODE=1 ARDUINO_USB_CDC_ON_BOOT=1
    LV_CONF_SKIP LV_MEM_CUSTOM=1 LV_COLOR_DEPTH=16 LV_COLOR_16_SWAP=0
    LV_MEM_CUSTOM_INCLUDE="PanelLvMemory.h"
    LV_MEM_CUSTOM_ALLOC=panelLvAlloc LV_MEM_CUSTOM_REALLOC=panelLvRealloc
    LV_MEM_CUSTOM_FREE=heap_caps_free
    LV_FONT_MONTSERRAT_14=1 LV_FONT_MONTSERRAT_18=1 LV_FONT_MONTSERRAT_24=1
    LV_FONT_MONTSERRAT_32=1 LV_FONT_MONTSERRAT_40=1)

if(EXISTS "${panel}/.secrets/influxdb-token")
    file(READ "${panel}/.secrets/influxdb-token" influx_token)
    string(STRIP "${influx_token}" influx_token)
    string(REPLACE "\\" "\\\\" influx_token "${influx_token}")
    string(REPLACE "\"" "\\\"" influx_token "${influx_token}")
    string(REPLACE "\n" "\\n" influx_token "${influx_token}")
    set(secret_header "${CMAKE_CURRENT_BINARY_DIR}/PanelBuildSecrets.h")
    file(WRITE "${secret_header}" "#define INFLUX_TOKEN_VALUE \"${influx_token}\"\n")
    target_compile_options(${COMPONENT_LIB} PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include ${secret_header}>")
endif()
