/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_FORECAST*/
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
    let foCfg_refreshes = [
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

    let foCfg_services = [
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

    const { obj, isNew } = foList.open(id, {
        enabled: false,
        name: "",

        kwp: 0,
        lat: settings.sun.lat,
        lon: settings.sun.lon,
        azi: 0,
        ele: 0,

        refresh: 0,
        service: 0,
        apiKey: ""
    })

    var html = CfgList.tabbedBody([
        ["{#FO_CFG_TAB_GENERAL}", [
            divRow("{#FO_CFG_ENABLED}:",
                checkbox("foCfg_enabled", "", obj.enabled)
            ),
            divRow("{#FO_CFG_NAME}:",
                ml("input", { id: "foCfg_name", class: "text", type: "text", value: obj.name }, null)
            ),
        ]],
        ["{#FO_CFG_TAB_PROPERTIES}", [
            divRow("{#FO_CFG_KWP}:",
                ml("input", { id: "foCfg_kwp", class: "text", type: "number", min: "0", max: "100", step: "0.01", value: Math.round(obj.kwp * 100) / 100 }, null)
            ),
            divRow("{#FO_CFG_LAT}:",
                ml("input", { id: "foCfg_lat", class: "text", type: "number", step: "any", value: Math.round(obj.lat * 100000) / 100000 }, null)
            ),
            divRow("{#FO_CFG_LON}:",
                ml("input", { id: "foCfg_lon", class: "text", type: "number", step: "any", value: Math.round(obj.lon * 100000) / 100000 }, null)
            ),
            divRow("{#FO_CFG_AZI}:",
                ml("input", { id: "foCfg_azi", class: "text", type: "number", min: "0", max: "360", step: "1", value: obj.azi }, null)
            ),
            divRow("{#FO_CFG_ELE}:",
                ml("input", { id: "foCfg_ele", class: "text", type: "number", min: "0", max: "90", step: "1", value: obj.ele }, null)
            ),
        ]],
        ["{#FO_CFG_TAB_SERVICE}", [
            divRow("{#FO_CFG_REFRESH}:",
                select(null, obj.refresh, foCfg_refreshes, { id: "foCfg_refresh" })
            ),
            divRow("{#FO_CFG_SERVICE}:",
                select(null, obj.service, foCfg_services, { id: "foCfg_service" })
                // TODO: hide unused elements depending on the service ... wait until all services are available
            ),
            divRow("{#FO_CFG_APIKEY}:",
                ml("input", { id: "foCfg_apiKey", class: "text", type: "text", value: obj.apiKey }, null)
            ),
        ]]
    ], CfgList.footer(() => save(), decode(isNew ? "{#BTN_ADD}" : "{#BTN_CLOSE}")))

    modal("{#FO_BTN_CFG_EDIT}: " + obj.name, html)

    function save() {
        foList.commit({
            // General
            id: obj.id,
            pos: obj.pos,
            modified: true,
            enabled: get("foCfg_enabled"),
            name: get("foCfg_name"),
            // Properties
            kwp: get("foCfg_kwp"),
            lat: get("foCfg_lat"),
            lon: get("foCfg_lon"),
            azi: get("foCfg_azi"),
            ele: get("foCfg_ele"),
            // Service
            refresh: get("foCfg_refresh"),
            service: get("foCfg_service"),
            apiKey: get("foCfg_apiKey")
        }, isNew)
    }
}
/*ENDIF_ENABLE_PLUGIN_FORECAST*/
