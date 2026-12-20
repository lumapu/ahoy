import os
from datetime import date
import json
import re

def readVersion(path, infile):
    with open(path + infile, "r") as f:
        content = f.read()

    values = dict(re.findall(r"^\s*#define\s+(VERSION_(?:MAJOR|MINOR|PATCH|DEV))\s+(\d+)\b", content, re.MULTILINE))
    required = ("VERSION_MAJOR", "VERSION_MINOR", "VERSION_PATCH", "VERSION_DEV")
    missing = [key for key in required if key not in values]
    if missing:
        raise RuntimeError("missing version defines: " + ", ".join(missing))

    versionnumber = ".".join(values[key] for key in required[:3])
    if int(values["VERSION_DEV"]) > 0:
        versionnumber += "." + values["VERSION_DEV"]
    version = date.today().strftime("%y%m%d") + "_ahoy_" + versionnumber
    return [versionnumber, version]


def buildManifest(path, infile, outfile):
    version = readVersion(path, infile)
    sha = os.getenv("SHA",default="sha")
    data = {}
    data["name"] = "AhoyDTU - Development"
    data["version"] = version[0]
    data["new_install_prompt_erase"] = 1
    data["builds"] = []

    esp32 = {}
    esp32["chipFamily"] = "ESP32"
    esp32["parts"] = []
    esp32["parts"].append({"path": "ESP32/bootloader.bin", "offset": 4096})
    esp32["parts"].append({"path": "ESP32/partitions.bin", "offset": 32768})
    esp32["parts"].append({"path": "ESP32/ota.bin", "offset": 57344})
    esp32["parts"].append({"path": "ESP32/" + version[1] + "_" + sha + "_esp32-wroom32.bin", "offset": 65536})
    data["builds"].append(esp32)

    esp32s2 = {}
    esp32s2["chipFamily"] = "ESP32-S2"
    esp32s2["parts"] = []
    esp32s2["parts"].append({"path": "ESP32-S2/bootloader.bin", "offset": 4096})
    esp32s2["parts"].append({"path": "ESP32-S2/partitions.bin", "offset": 32768})
    esp32s2["parts"].append({"path": "ESP32-S2/ota.bin", "offset": 57344})
    esp32s2["parts"].append({"path": "ESP32-S2/" + version[1] + "_" + sha + "_esp32-s2-mini.bin", "offset": 65536})
    data["builds"].append(esp32s2)

    esp32s3 = {}
    esp32s3["chipFamily"] = "ESP32-S3"
    esp32s3["parts"] = []
    esp32s3["parts"].append({"path": "ESP32/bootloader.bin", "offset": 4096})
    esp32s3["parts"].append({"path": "ESP32/partitions.bin", "offset": 32768})
    esp32s3["parts"].append({"path": "ESP32/ota.bin", "offset": 57344})
    esp32s3["parts"].append({"path": "ESP32-S3/" + version[1] + "_" + sha + "_fusion.bin", "offset": 65536})
    data["builds"].append(esp32s3)

    esp8266 = {}
    esp8266["chipFamily"] = "ESP8266"
    esp8266["parts"] = []
    esp8266["parts"].append({"path": "ESP8266/" + version[1] + "_" + sha + "_esp8266.bin", "offset": 0})
    data["builds"].append(esp8266)

    jsonString = json.dumps(data, indent=2)

    fp = open(path + "../firmware/" + outfile, "w")
    fp.write(jsonString)
    fp.close()

    
buildManifest("", "version.h", "manifest.json")
