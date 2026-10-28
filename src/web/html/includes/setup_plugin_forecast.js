/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_FORECAST*/
const foRefreshes = [
    [0, "{#FO_CFG_REFRESH_0}"],
    [900, "{#FO_CFG_REFRESH_15M}"],
    [1800, "{#FO_CFG_REFRESH_30M}"],
    [3600, "{#FO_CFG_REFRESH_1H}"],
    [7200, "{#FO_CFG_REFRESH_2H}"],
    [10800, "{#FO_CFG_REFRESH_3H}"],
    [14400, "{#FO_CFG_REFRESH_4H}"],
    [21600, "{#FO_CFG_REFRESH_6H}"],
    [43200, "{#FO_CFG_REFRESH_12H}"],
    [86400, "{#FO_CFG_REFRESH_24H}"]
]

const foServices = [
    [0, "None"]
    /*IF_ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT*/
    , [1, "MQTT"]
    /*ENDIF_ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT*/
    /*IF_ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR*/
    , [2, "forecast.solar"]
    /*ENDIF_ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR*/
    /*IF_ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST*/
    , [3, "Solcast"]
    /*ENDIF_ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST*/
    /*IF_ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS*/
    , [4, "Meteomatics"]
    /*ENDIF_ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS*/
]

const foFields = [
    ...CfgList.tab("{#FO_CFG_TAB_GENERAL}", [
        { key: "enabled", id: "foCfg_enabled", label: "{#FO_CFG_ENABLED}:", type: "checkbox", def: false },
        { key: "name", id: "foCfg_name", label: "{#FO_CFG_NAME}:", type: "text", def: "" }
    ]),
    ...CfgList.tab("{#FO_CFG_TAB_PROPERTIES}", [
        { key: "kwp", id: "foCfg_kwp", label: "{#FO_CFG_KWP}:", type: "number", attrs: { min: "0", max: "100", step: "0.01" }, fmt: (v) => Math.round(v * 100) / 100, def: 0 },
        { key: "lat", id: "foCfg_lat", label: "{#FO_CFG_LAT}:", type: "number", attrs: { step: "any" }, fmt: (v) => Math.round(v * 100000) / 100000, def: () => settings.sun.lat },
        { key: "lon", id: "foCfg_lon", label: "{#FO_CFG_LON}:", type: "number", attrs: { step: "any" }, fmt: (v) => Math.round(v * 100000) / 100000, def: () => settings.sun.lon },
        { key: "azi", id: "foCfg_azi", label: "{#FO_CFG_AZI}:", type: "number", attrs: { min: "0", max: "360", step: "1" }, def: 0 },
        { key: "ele", id: "foCfg_ele", label: "{#FO_CFG_ELE}:", type: "number", attrs: { min: "0", max: "90", step: "1" }, def: 0 }
    ]),
    ...CfgList.tab("{#FO_CFG_TAB_SERVICE}", [
        { key: "refresh", id: "foCfg_refresh", label: "{#FO_CFG_REFRESH}:", type: "select", options: foRefreshes, def: 0 },
        // TODO: hide unused elements depending on the service ... wait until all services are available
        { key: "service", id: "foCfg_service", label: "{#FO_CFG_SERVICE}:", type: "select", options: foServices, def: 0 },
        { key: "apiKey", id: "foCfg_apiKey", label: "{#FO_CFG_APIKEY}:", type: "text", def: "" }
    ])
]

const foList = new CfgList({
    path: "fo",
    // the backend may omit cfgs, saveConfig() already falls back to []
    items: () => settings.fo.cfgs || (settings.fo.cfgs = []),
    nameLabel: "{#FO_CFG_NAME}",
    addLabel: "{#FO_BTN_CFG_ADD}",
    modal: (id) => foModal(id)
})

function getForecastCfgs() {
    return foList.render()
}

function foModal(id) {
    foList.edit(id, foFields, { title: "{#FO_BTN_CFG_EDIT}" })
}
/*ENDIF_ENABLE_PLUGIN_FORECAST*/
