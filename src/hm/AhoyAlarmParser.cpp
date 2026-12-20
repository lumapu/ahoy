//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hm/AhoyAlarmParser.hpp"
#include "hm/common/InverterDataFields.hpp"

void AhoyAlarmParser::parseAlarmLog(const uint8_t* pyld, uint16_t len, AlarmCallback cb) {
    uint16_t startOff = 2;
    while (startOff + AhoyLib::AlarmDataLogEntryLength <= len) {
        uint16_t wCode           = ((uint16_t)pyld[startOff]) << 8 | pyld[startOff + 1];
        uint32_t startTimeOffset = 0, endTimeOffset = 0;
        uint32_t start, endTime;

        // check if is AM or PM
        startTimeOffset = ((wCode >> 13) & 0x01) * 12 * 60 * 60;
        if (((wCode >> 12) & 0x01) != 0)
            endTimeOffset = 12 * 60 * 60;

        start   = (((uint16_t)pyld[startOff + 4] << 8) | ((uint16_t)pyld[startOff + 5])) + startTimeOffset;
        endTime = (((uint16_t)pyld[startOff + 6] << 8) | ((uint16_t)pyld[startOff + 7])) + endTimeOffset;

        // Bits 12/13 of wCode are AM/PM flags. The actual alarm/event ID
        // occupies the lower 12 bits.
        const uint16_t alarmCode = wCode & 0x0FFF;
        uint16_t seqIdx          = ((uint16_t)pyld[startOff + 2] << 8) | pyld[startOff + 3];
        cb(AlarmEntry(0, alarmCode, start, endTime, seqIdx));

        startOff += AhoyLib::AlarmDataLogEntryLength;
    }
}

String AhoyAlarmParser::getAlarmStr(uint16_t alarmCode, AhoyLib::Generation generation) {
    switch (alarmCode) { // breaks are intentionally missing!
        case 1:
            return String("Inverter start");
        case 2:
            return String("Time calibration");
        case 3:
            return String("EEPROM reading and writing error during operation");
        case 4:
            return String("Offline");
        case 5:
            return String("Internal communication error (SCI, DSP-radio link)");
        case 11:
            return String("Grid voltage surge");
        case 12:
            return String("Grid voltage sharp drop");
        case 13:
            return String("Grid frequency mutation");
        case 14:
            return String("Grid phase mutation");
        case 15:
            return String("Grid transient fluctuation");
        case 36:
            return String("INV overvoltage or overcurrent");
        case 46:
            return String("FB-A: overcurrent");
        case 47:
            return String("FB-B: overcurrent");
        case 48:
            return String("FB-A: clamp overvoltage");
        case 49:
            return String("FB-B: clamp overvoltage");
        case 50:
            return String("FB-C: overcurrent");
        case 51:
            return String("FB-C: clamp overvoltage");
        case 61:
            return String("Calibration parameter error");
        case 62:
            return String("System configuration parameter error");
        case 63:
            return String("Abnormal power generation data");
        case 71:
            return String("Grid overvoltage load reduction (VW) function enable");
        case 72:
            return String("Power grid over-frequency load reduction (FW) function enable");
        case 73:
            return String("Over-temperature load reduction (TW) function enable");
        case 74:
            return String("Load reduction curve 2 function enable");
        case 75:
            return String("Load reduction curve 3 function enable");
        case 95:
            return String("PV-1: Module in suspected shadow");
        case 96:
            return String("PV-2: Module in suspected shadow");
        case 97:
            return String("PV-3: Module in suspected shadow");
        case 98:
            return String("PV-4: Module in suspected shadow");
        case 121:
            return String("Over temperature protection");
        case 122:
            return String("Microinverter is suspected of being stolen");
        case 123:
            return String("Locked by remote control");
        case 124:
            return String("Shut down by remote control");
        case 125:
            return String("Grid configuration parameter error");
        case 126:
            return String("EEPROM reading and writing error");
        case 127:
            return String("Firmware error");
        case 128:
            return String("Hardware configuration error");
        case 129:
            return String("Abnormal bias");
        case 130:
            return String("Offline");
        case 141:
            return String("Grid: Grid overvoltage");
        case 142:
            return String("Grid: 10 min value grid overvoltage");
        case 143:
            return String("Grid: Grid undervoltage");
        case 144:
            return String("Grid: Grid overfrequency");
        case 145:
            return String("Grid: Grid underfrequency");
        case 146:
            return String("Grid: Rapid grid frequency change rate");
        case 147:
            return String("Grid: Power grid outage");
        case 148:
            return String("Grid: Grid disconnection");
        case 149:
            return String("Grid: Island detected");
        case 150:
            return String("DCI exceeded");
        case 151:
            return String("Grid: Severe grid wave distortion");
        case 171:
            return String("Grid: Abnormal phase difference between phase to phase");
        case 181:
            return String("Abnormal insulation impedance");
        case 182:
            return String("Abnormal grounding");
        case 205:
            return String("MPPT-A: Input overvoltage");
        case 206:
            return String("MPPT-B: Input overvoltage");
        case 207:
            return String("MPPT-A: Input undervoltage");
        case 208:
            return String("MPPT-B: Input undervoltage");
        case 209:
            return String("PV-1: No input");
        case 210:
            return String("PV-2: No input");
        case 211:
            return String("PV-3: No input");
        case 212:
            return String("PV-4: No input");
        case 213:
            return String("MPPT-A: PV-1 & PV-2 abnormal wiring");
        case 214:
            return String("MPPT-B: PV-3 & PV-4 abnormal wiring");
        case 215:
            return (AhoyLib::Generation::HMT == generation) ? String("MPPT-C: Input overvoltage")
                                                            : String("PV-1: Input overvoltage");
        case 216:
            return (AhoyLib::Generation::HMT == generation) ? String("MPPT-C: Input undervoltage")
                                                            : String("PV-1: Input undervoltage");
        case 217:
            return (AhoyLib::Generation::HMT == generation) ? String("PV-5: No input")
                                                            : String("PV-2: Input overvoltage");
        case 218:
            return (AhoyLib::Generation::HMT == generation) ? String("PV-6: No input")
                                                            : String("PV-2: Input undervoltage");
        case 219:
            return (AhoyLib::Generation::HMT == generation) ? String("MPPT-C: PV-5 & PV-6 abnormal wiring")
                                                            : String("PV-3: Input overvoltage");
        case 220:
            return String("PV-3: Input undervoltage");
        case 221:
            return (AhoyLib::Generation::HMT == generation) ? String("Abnormal wiring of grid neutral line")
                                                            : String("PV-4: Input overvoltage");
        case 222:
            return String("PV-4: Input undervoltage");
        case 223:
            return String("Unknown - low Light");
        case 301:
            return String("FB-A: internal short circuit failure");
        case 302:
            return String("FB-B: internal short circuit failure");
        case 303:
            return String("FB-A: overcurrent protection failure");
        case 304:
            return String("FB-B: overcurrent protection failure");
        case 305:
            return String("FB-A: clamp circuit failure");
        case 306:
            return String("FB-B: clamp circuit failure");
        case 307:
            return String("INV power device failure");
        case 308:
            return String("INV overcurrent or overvoltage protection failure");
        case 309:
            return String("FB-C: internal short circuit failure");
        case 310:
            return (AhoyLib::Generation::HMT == generation) ? String("FB-C: overcurrent protection failure")
                                                            : String("Hardware error code 310");
        case 311:
            return (AhoyLib::Generation::HMT == generation) ? String("FB-C: clamp circuit failure")
                                                            : String("Hardware error code 311");
        case 312:
            return String("FB-D: internal short circuit failure");
        case 313:
            return String("FB-D: overcurrent protection failure");
        case 314:
            return String("FB-D: clamp circuit failure");
        case 5011:
            return String("PV-1: MOSFET overcurrent (II)");
        case 5012:
            return String("PV-2: MOSFET overcurrent (II)");
        case 5013:
            return String("PV-3: MOSFET overcurrent (II)");
        case 5014:
            return String("PV-4: MOSFET overcurrent (II)");
        case 5020:
            return String("H-bridge MOSFET overcurrent or H-bridge overvoltage");
        case 5041:
            return String("PV-1: current overcurrent (II)");
        case 5042:
            return String("PV-2: current overcurrent (II)");
        case 5043:
            return String("PV-3: current overcurrent (II)");
        case 5044:
            return String("PV-4: current overcurrent (II)");
        case 5051:
            return String("PV Input 1 Overvoltage/Undervoltage");
        case 5052:
            return String("PV Input 2 Overvoltage/Undervoltage");
        case 5053:
            return String("PV Input 3 Overvoltage/Undervoltage");
        case 5054:
            return String("PV Input 4 Overvoltage/Undervoltage");
        case 5060:
            return String("Abnormal bias");
        case 5070:
            return String("Over temperature protection");
        case 5080:
            return String("Grid Overvoltage/Undervoltage");
        case 5090:
            return String("Grid Overfrequency/Underfrequency");
        case 5100:
            return String("Island detected");
        case 5110:
            return String("GFDI");
        case 5120:
            return String("EEPROM reading and writing error");
        case 5141:
        case 5142:
        case 5143:
        case 5144:
            return String("FB clamp overvoltage");
        case 5150:
            return String("10 min value grid overvoltage");
        case 5160:
            return String("Grid transient fluctuation");
        case 5200:
            return String("Firmware error");
        case 8310:
            return String("Shut down by remote control");
        case 8320:
            return String("Locked by remote control");
        case 9000:
            return String("Microinverter is suspected of being stolen");
        default:
            return String("Unknown");
    }
}
