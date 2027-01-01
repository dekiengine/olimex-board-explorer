#include "data/Topics.h"

static constexpr std::string_view kGroundSaid =
    "Zero volts, the way back for all the current on the board. A sheet of copper inside joins the points "
    "lit here, and most of the board's red area hides more of it. A meter's black lead or a scope's clip goes on one "
    "of these.";

constinit const std::string_view kGroundText = kGroundSaid;

// Checked against Olimex's schematic and the chips' data sheets.
static constexpr Topic kAllTopics[] = {
    { "Processor",
      "ESP32-P4",
      "Two RISC-V cores and 32 MB of memory in one chip. It draws all that you see here by itself: no Linux, no "
      "graphics card. The flash beside it keeps the program while the power is off.",
      { "U1", "U3", "Q3", "Q1" },
      false,
      0x5CE1FFu },
    { "Picture",
      "HDMI",
      "The processor sends the picture out as MIPI DSI, the signal made for phone screens. A second chip turns it "
      "into HDMI, so any TV or monitor will do. Ground, in green, runs among its wires to keep them quiet.",
      { "U12", "HDMI1", "U1", "Q6" },
      false,
      0xFF8A5Cu },
    { "USB",
      "Four USB ports",
      "A hub chip makes four ports of one of the processor's, for a keyboard, a mouse and more. The USB-C port goes "
      "to the processor by itself: it brings in the power, and new programs.",
      { "U7", "USB_HOST1-2", "USB_HOST3-4", "U1", "Q4", "USB-Serial/JTAG1" },
      false,
      0x7CE38Bu },
    { "Network",
      "Ethernet",
      "100 Mbit a second over a cable. The chip that speaks to the network sits here on the back, close to its "
      "connector. With an add-on module, the same cable can power the board.",
      { "U2", "LAN1", "U1", "Q2" },
      true,
      0xFFD166u },
    { "Sound",
      "Headphones and microphone",
      "The ES8311 turns numbers into sound and a microphone's sound back into numbers. It has a supply of its own, "
      "so the rest of the board is not heard.",
      { "U8", "HEADSETS1", "U1", "VR2" },
      true,
      0xC79BFFu },
    { "Storage",
      "Memory card",
      "A microSD card is read over four wires at once, for pictures, music or logs. A small switch lets the "
      "processor turn the card off and on again.",
      { "MICRO_SD1", "U1", "FET1", "RM1" },
      false,
      0x8FB8FFu },
    { "Power",
      "From 5 V down to 1",
      "Most chips here run on 3.3 V or less. Small switching regulators make it from the 5 V of the USB-C port, or "
      "from a battery, which is charged while there is power.",
      { "U13", "U15", "U14", "U4", "U5", "VR1" },
      true,
      0xFF6B7Au,
      { "+5V_USB", "+5V_EXT", "VBAT", "DCDC_VIN", "+5V", "+3.3V", "VDD_CORE", "VCC_1.8V" } },
    { "Camera and display",
      "MIPI connectors",
      "Two ribbon connectors for a camera and a small display. The display's wires are the HDMI chip's too, so it is "
      "one or the other. They run in pairs of one length: both halves of a signal must arrive together.",
      { "MIPI-CSI1", "MIPI-DSI1", "U1" },
      false,
      0x5CF0C8u },
    // No parts: the ground is what is lit.
    { "Ground", "Ground (GND)", kGroundSaid, {}, false, 0x68CD7Cu },
};

constinit const std::span<const Topic> kTopics = kAllTopics;
