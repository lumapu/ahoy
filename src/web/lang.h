//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __LANG_HPP__
    #define __LANG_HPP__

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define REBOOT_ESP_APPLY_CHANGES "starte AhoyDTU neu, um die Änderungen zu speichern"
    #else /*LANG_EN*/
        #define REBOOT_ESP_APPLY_CHANGES "reboot AhoyDTU to apply all your configuration changes"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define TIME_NOT_SET "keine gültige Zeit, daher keine Kommunikation zum Wechselrichter möglich"
    #else /*LANG_EN*/
        #define TIME_NOT_SET "time not set. No communication to inverter possible"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define WAS_IN_CH_12_TO_14 "Der ESP war in WLAN Kanal 12 bis 14, was uU. zu Abstürzen führt"
    #else /*LANG_EN*/
        #define WAS_IN_CH_12_TO_14 "Your ESP was in wifi channel 12 to 14. It may cause reboots of your AhoyDTU"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define PATH_NOT_FOUND "Pfad nicht gefunden: "
    #else /*LANG_EN*/
        #define PATH_NOT_FOUND "Path not found: "
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define INCOMPLETE_INPUT "Unvollständige Eingabe"
    #else /*LANG_EN*/
        #define INCOMPLETE_INPUT "Incomplete input"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define INVALID_INPUT "Ungültige Eingabe"
    #else /*LANG_EN*/
        #define INVALID_INPUT "Invalid input"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define NOT_ENOUGH_MEM "nicht genügend Speicher"
    #else /*LANG_EN*/
        #define NOT_ENOUGH_MEM "Not enough memory"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define DESER_FAILED "Deserialisierung fehlgeschlagen"
    #else /*LANG_EN*/
        #define DESER_FAILED "Deserialization failed"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define INV_NOT_FOUND "Wechselrichter nicht gefunden!"
    #else /*LANG_EN*/
        #define INV_NOT_FOUND "inverter not found!"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define FACTORY_RESET "Ahoy auf Werkseinstellungen zurücksetzen"
    #else /*LANG_EN*/
        #define FACTORY_RESET "Ahoy Factory Reset"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define BTN_REBOOT "Ahoy neustarten"
    #else /*LANG_EN*/
        #define BTN_REBOOT "Reboot"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define BTN_REBOOT "Ahoy neustarten"
    #else /*LANG_EN*/
        #define BTN_REBOOT "Reboot"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define BTN_YES "ja"
    #else /*LANG_EN*/
        #define BTN_YES "yes"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define BTN_NO "nein"
    #else /*LANG_EN*/
        #define BTN_NO "no"
    #endif

    #if defined(LANG_DE) && !defined(AHOY_MULTILINGUAL)
        #define BTN_COREDUMP "CoreDump herunterladen"
    #else /*LANG_EN*/
        #define BTN_COREDUMP "download CoreDump"
    #endif

#endif /*__LANG_HPP__*/
