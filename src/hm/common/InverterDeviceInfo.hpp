//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __AHOY_INVERTER_DEVICE_INFO_HPP__
#define __AHOY_INVERTER_DEVICE_INFO_HPP__

#pragma once

#include <cstdint>

namespace AhoyLib
{

struct InverterPowerCapacity {
    uint32_t partNumber;
    uint16_t capacity;
} ;

// https://github.com/lumapu/ahoy/issues/1111
// Hardware number:
// 0xAABBCCDD
//   ^^ ------- always 10 (for MI, HM, HMS, HMT)
//     ^ ------ 0 = MI
//              1 = HM
//              1, 2 = HMS (version)
//              3 = HMT
//              5 = MIT
//      ^ ----- 0 = 1 Input
//              1 = 2 Inputs
//              2 = 4 Inputs
//              3 = 6 Inputs
//       ^ ---- 0 = smallest with x inputs
//              7 = biggest with x inputs

const InverterPowerCapacity inverterPowerCapacity[] = {
    // MI 2nd gen; only 0x001311 is tested,
    //                  others (starting with MI-250) according to https://github.com/lumapu/ahoy/issues/1111#issuecomment-1698100571
    { 0x000111,  250 },
    { 0x000311,  300 },
    { 0x000411,  350 },
    { 0x001111,  500 },
    { 0x001311,  600 },
    { 0x001321,  600 },
    { 0x001421,  700 },
    { 0x001411,  700 },
    { 0x002111, 1000 },
    { 0x002311, 1200 },
    { 0x002511, 1500 },
    { 0x002411, 1500 },

    // MI 3rd gen
    { 0x100000,  250 },
    { 0x100010,  300 },
    { 0x100020,  350 },
    { 0x100030,  400 },
    { 0x100100,  500 },
    { 0x100110,  600 },
    { 0x100120,  700 },
    { 0x100130,  800 },
    { 0x100200, 1000 },
    { 0x100210, 1200 },
    { 0x100230, 1500 },

    // HM
    { 0x101010,  300 },
    { 0x101020,  350 },
    { 0x101030,  400 },
    { 0x101040,  400 },
    { 0x101110,  600 }, // [TSOL800(DE) ..20, HWv=2.66], [HM-600 ..20, HWv=2.66]
    { 0x101120,  700 },
    { 0x101130,  800 },
    { 0x101140,  800 },
    { 0x101200, 1000 },
    { 0x101210, 1200 },
    { 0x101230, 1500 },

    // HMS
    { 0x102021,  350 },
    { 0x102041,  400 },
    { 0x101051,  450 },
    { 0x101071,  500 },
    { 0x102111,  600 },
    { 0x101120,  700 },
    { 0x102141,  800 },
    { 0x101151,  900 },
    { 0x102171, 1000 },
    { 0x102241, 1600 },
    { 0x101251, 1800 },
    { 0x102251, 1800 },
    { 0x101271, 2000 }, // v1 grey backplane, 14A
    { 0x102271, 2000 }, // v2 black backplane, 16A

    // HMT
    { 0x103241, 1600 }, // -4T
    { 0x103251, 1800 }, // -4T
    { 0x103271, 2000 }, // -4T
    { 0x103311, 1800 }, // -6T
    { 0x103331, 2250 }, // -6T

    // MIT
    { 0x105331, 5000 }, // MIT-5000-8T
    { 0x106491, 5000 }  // MIT-5000-8T
};

}// namespace

#endif /* __AHOY_INVERTER_DEVICE_INFO_HPP__ */
