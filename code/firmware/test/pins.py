"""Compare the live board's MCU pads with the firmware. Does not run DRC."""
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
pcb = (root.parents[1] / "pcb/head" / "B.R.I.C.K.kicad_pcb").read_text()
header = (root / "include/PinMap.h").read_text()
pins = {name: int(pin) for name, pin in re.findall(r"(\w+)\s*=\s*(\d+)", header)}
signals = {
    "LED": "Net-(D1-A)", "TOUCH": "/Touch", "BOOT": "/BOOT",
    "BACKLIGHT": "/BL_PWM", "DC": "/TFT_DC", "CS": "/TFT_CS",
    "SCK": "/SCK_SRC", "MOSI": "/MOSI_SRC", "RESET": "/TFT_RST",
    "MIC_EN": "/MIC_EN", "AMP_EN": "/AMP_EN", "AUDIO_OUT": "/AUDIO_OUT",
    "WS": "/WS", "MIC_DATA": "/MIC_DATA", "BCLK": "/BCLK", "SERVO": "/SERVO"
}
module = next(f for f in pcb.split('\n\t(footprint ') if 'property "Reference" "U2"' in f)
pads = {net: int(pin) for net,pin in re.findall(r'\(net "([^"]+)"\)\s+\(pinfunction "IO(\d+)_',module)}
assert pins == {name: pads[net] for name,net in signals.items()}, pins
print(f"PASS {len(pins)} pins match U2")
