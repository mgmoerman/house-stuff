cmake_minimum_required(VERSION 3.16)

set(ESP_MATTER_PATH "$ENV{ESP_MATTER_PATH}")
set(MATTER_SDK_PATH "${ESP_MATTER_PATH}/connectedhomeip/connectedhomeip")
set(EXTRA_COMPONENT_DIRS
    "${ESP_MATTER_PATH}/components"
    "${ESP_MATTER_PATH}/connectedhomeip/connectedhomeip/config/esp32/components")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(wall_panel_matter)
# ONX exposes UART0 through a WCH bridge. JC uses the ESP32 USB Serial/JTAG port.
if(PANEL_BOARD STREQUAL "onx3248g035")
    set(usb_cdc_on_boot 0)
else()
    set(usb_cdc_on_boot 1)
endif()
idf_component_get_property(arduino_core espressif__arduino-esp32 COMPONENT_LIB)
idf_component_get_property(dashboard main COMPONENT_LIB)
foreach(component IN ITEMS "${arduino_core}" "${dashboard}")
    target_compile_definitions(${component} PRIVATE
        ARDUINO_USB_MODE=1 ARDUINO_USB_CDC_ON_BOOT=${usb_cdc_on_boot})
endforeach()
idf_build_set_property(CXX_COMPILE_OPTIONS
    "-DCHIP_HAVE_CONFIG_H;-Wno-overloaded-virtual;-Wno-error=unused-result" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-D_NO_GENERIC_THREAD_NETWORK_COMMISSIONING_DRIVER_" APPEND)
idf_build_set_property(COMPILE_OPTIONS
    "-Wno-format-nonliteral;-Wno-format-security;-Wformat=0" APPEND)
