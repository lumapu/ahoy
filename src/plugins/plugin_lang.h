//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __PLUGINLANG_HPP__
#define __PLUGINLANG_HPP__

#ifdef LANG_DE
    #define STR_MONTHNAME_3_CHAR_LIST "ErrJanFebMrzAprMaiJunJulAugSepOktNovDez"
    #define STR_DAYNAME_3_CHAR_LIST   "ErrSonMonDieMitDonFreSam"
    #define STR_OFFLINE               "aus"
    #define STR_ONLINE                "aktiv"
    #define STR_NO_INVERTER           "kein inverter"
    #define STR_NO_WIFI               "Netzwerk getrennt"
    #define STR_VERSION               "Version"
    #define STR_ACTIVE_INVERTERS      "aktive WR"
    #define STR_TODAY                 "Tag"
    #define STR_TOTAL                 "Gesamt"
#elif defined(LANG_FR)
    #define STR_MONTHNAME_3_CHAR_LIST "ErrJanFevMarAvrMaiJunJulAouSepOctNovDec"
    #define STR_DAYNAME_3_CHAR_LIST   "ErrDimLunMarMerJeuVenSam"
    #define STR_OFFLINE               "hors ligne"
    #define STR_ONLINE                "en ligne"
    #define STR_NO_INVERTER           "pas d'onduleur"
    #define STR_NO_WIFI               "reseau deconnecte"
    #define STR_VERSION               "Version"
    #define STR_ACTIVE_INVERTERS      "onduleurs actifs"
    #define STR_TODAY                 "Jour"
    #define STR_TOTAL                 "Total"
#elif defined(LANG_NL)
    #define STR_MONTHNAME_3_CHAR_LIST "ErrJanFebMrtAprMeiJunJulAugSepOktNovDec"
    #define STR_DAYNAME_3_CHAR_LIST   "ErrZonMaaDinWoeDonVriZat"
    #define STR_OFFLINE               "offline"
    #define STR_ONLINE                "online"
    #define STR_NO_INVERTER           "geen omvormer"
    #define STR_NO_WIFI               "netwerk niet verbonden"
    #define STR_VERSION               "Versie"
    #define STR_ACTIVE_INVERTERS      "actieve omvormers"
    #define STR_TODAY                 "Vandaag"
    #define STR_TOTAL                 "Totaal"
#else
    #define STR_MONTHNAME_3_CHAR_LIST "ErrJanFebMarAprMayJunJulAugSepOctNovDec"
    #define STR_DAYNAME_3_CHAR_LIST   "ErrSunMonTueWedThuFriSat"
    #define STR_OFFLINE               "offline"
    #define STR_ONLINE                "online"
    #define STR_NO_INVERTER           "no inverter"
    #define STR_NO_WIFI               "Network not connected"
    #define STR_VERSION               "Version"
    #define STR_ACTIVE_INVERTERS      "active Inv"
    #define STR_TODAY                 "Day"
    #define STR_TOTAL                 "Total"
#endif

#endif /*__PLUGINLANG_HPP__*/
