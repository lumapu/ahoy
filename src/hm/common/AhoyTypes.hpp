//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __AHOYTYPES_HPP__
#define __AHOYTYPES_HPP__

#include <Arduino.h>

#include <type_traits>
#include <cstdint>
#include <variant>
#include <array>

namespace AhoyLib
{

using Timestamp = uint32_t;

union HmSerial
{
    uint64_t u64;
    uint8_t  b[8];
};

enum class Generation
{
    UNKOWN,
    MI,
    HM,
    HMS,
    HMT,
    MIT
};

// static constexpr std::array<const __FlashStringHelper*, 5> GenerationNames =
//     {
//         F("<unknown>"),
//         F("MI"),
//         F("HM"),
//         F("HMS"),
//         F("HMT"),
//         F("MIT")
//     };

enum class ActivePowerControlType : uint16_t
{
    AbsolutNonPersistent  = 0UL,    // 0x0000
    RelativNonPersistent  = 1UL,    // 0x0001
    AbsolutPersistent     = 256UL,  // 0x0100
    RelativPersistent     = 257UL   // 0x0101
} ;


} // namespace AhoyLib

#endif /*__AHOYTYPES_HPP__*/
