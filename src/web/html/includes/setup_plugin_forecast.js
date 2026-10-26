/*IF_ENABLE_PLUGIN_FORECAST*/
function getForecastCfgs() {
    let list = settings.fo.cfgs
    let html = []

    if (list.length) {
        html.push(
            ml("div", { class: "row my-3" }, [
                ml("div", { class: "col-1" }),
                ml("div", { class: "col-4 bold" }, "{#FO_CFG_NAME}"),
                ml("div", { class: "col-7" })
            ])
        )
    }

    if (undefined !== list) {
        if (list.length) {
            for (el of list) {
                if (el.pos === -1) // deleted
                    continue
                if (undefined === el.modified)
                    el.modified = false;

                html.push(
                    ml("div", { class: "row my-1 py-2 line" }, [
                        ml("div", { class: "col-1" }, badge(el.enabled)),
                        ml("div", { class: "col-4" }, el.name),
                        ml("div", { class: "col-7" }, ml("div", { class: "row", style: "justify-content: space-between" }, [
                            ml("div", {}),
                            ml("div", { class: "flex" }, [
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-id": el.id, style: "fill: var(--fg); cursor: pointer", onclick: function () { foModal(this.dataset.id) } }, getSvgPathes(iconGear)),
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-2", width: 20, height: 20, "data-pos": el.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.fo.cfgs, parseInt(this.dataset.pos), "down", "fo", getForecastCfgs) } }, getSvgPathes(iconExpand)),
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-pos": el.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.fo.cfgs, parseInt(this.dataset.pos), "up", "fo", getForecastCfgs) } }, getSvgPathes(iconColapse)),
                                mlNs("svg", { viewBox: "0 0 16 16", width: 20, height: 20, "data-pos": el.pos, style: "fill: red; cursor: pointer", onclick: function () { move(settings.fo.cfgs, parseInt(this.dataset.pos), "del", "fo", getForecastCfgs) } }, getSvgPathes(iconDel)),
                            ])
                        ]))
                    ])
                )
            }
        }
    }

    html.push(ml("div", { class: "row my-4", style: "justify-content: space-between" }, [
        ml("div", {}),
        ml("div", {}, ml("input", { type: "button", value: decode("{#FO_BTN_CFG_ADD}"), onclick: () => { foModal() } }))
    ]))

    return ml("div", { id: "fo" }, html)
}

function foModal(id) {

    function getFoById(id) {
        for (fo of settings.fo.cfgs) {
            if (fo.id == id)
                return fo
        }
        return undefined
    }

    function getFoPosById(id) {
        let i = 0
        for (fo of settings.fo.cfgs) {
            if (fo.id == id)
                return i
            i++
        }
        return undefined
    }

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

    let obj = {
        enabled: false,
        name: "",

        kwp: 0,
        lat: settings.sun.lat,
        lon: settings.sun.lon,
        azi: 0,
        ele: 0,

        refresh: 0,
        service: 0,
        apiKey: "",

        isNew: (undefined === id)
    }

    if (undefined === id) {
        let nextId = 0
        for (cfg of settings.fo.cfgs) {
            if (cfg.id >= nextId)
                nextId = cfg.id + 1
        }
        obj.id = nextId
        obj.pos = getNextPos(settings.fo.cfgs)
    } else {
        obj = getFoById(id)
    }

    var html = ml("div", {}, [
        tabs(["{#FO_CFG_TAB_GENERAL}", "{#FO_CFG_TAB_PROPERTIES}", "{#FO_CFG_TAB_SERVICE}"]),
        // General
        ml("div", { id: "div{#FO_CFG_TAB_GENERAL}", class: "tab-content" }, [
            // enabled
            divRow("{#FO_CFG_ENABLED}:",
                checkbox("foCfg_enabled", "", obj.enabled)
            ),
            // name
            divRow("{#FO_CFG_NAME}:",
                ml("input", { id: "foCfg_name", class: "text", type: "text", value: obj.name }, null)
            ),
        ]),
        // Properties
        ml("div", { id: "div{#FO_CFG_TAB_PROPERTIES}", class: "tab-content hide" }, [
            // kwp
            divRow("{#FO_CFG_KWP}:",
                ml("input", { id: "foCfg_kwp", class: "text", type: "number", min: "0", max: "100", step: "0.01", value: Math.round(obj.kwp * 100) / 100 }, null)
            ),
            // latitude
            divRow("{#FO_CFG_LAT}:",
                ml("input", { id: "foCfg_lat", class: "text", type: "number", step: "any", value: Math.round(obj.lat * 100000) / 100000 }, null)
            ),
            // longitude
            divRow("{#FO_CFG_LON}:",
                ml("input", { id: "foCfg_lon", class: "text", type: "number", step: "any", value: Math.round(obj.lon * 100000) / 100000 }, null)
            ),
            // azimuth
            divRow("{#FO_CFG_AZI}:",
                ml("input", { id: "foCfg_azi", class: "text", type: "number", min: "0", max: "360", step: "1", value: obj.azi }, null)
            ),
            // elevation
            divRow("{#FO_CFG_ELE}:",
                ml("input", { id: "foCfg_ele", class: "text", type: "number", min: "0", max: "90", step: "1", value: obj.ele }, null)
            ),
        ]),
        // Service
        ml("div", { id: "div{#FO_CFG_TAB_SERVICE}", class: "tab-content hide" }, [
            // refresh
            divRow("{#FO_CFG_REFRESH}:",
                select(null, obj.refresh, foCfg_refreshes, { id: "foCfg_refresh" })
            ),
            // service
            divRow("{#FO_CFG_SERVICE}:",
                select(null, obj.service, foCfg_services, { id: "foCfg_service" })
                // //                            select(null, obj.type, pmTypes, {id: "pmCfg_type", onchange: function() {hidePmTypeSettings(this)}})
                // // TODO: überflüssige Elemente ausblenden wenn nicht benötigt ... warten bis alle Elemente vorhanden sind
            ),
            // apiKey
            divRow("{#FO_CFG_APIKEY}:",
                ml("input", { id: "foCfg_apiKey", class: "text", type: "text", value: obj.apiKey }, null)
            ),
        ]),
        // Global
        ml("div", { class: "row mt-5", style: "justify-content: space-between" }, [
            ml("div", { id: "res" }, ""),
            ml("div", { class: "flex" }, [
                ml("input", { type: "button", value: "{#BTN_CANCEL}", class: "mr-2", onclick: function () { modalClose() } }),
                ml("input", { type: "button", value: decode((undefined === id) ? "{#BTN_ADD}" : "{#BTN_CLOSE}"), onclick: function () { save(obj.id, obj.isNew, obj.pos) } })
            ])
        ])
    ]);

    modal("{#FO_BTN_CFG_EDIT}: " + obj.name, html)

    function save(id, isNew, pos) {
        let el = {
            // General
            id: id,
            pos: pos,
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
        }

        if (!isNew)
            settings.fo.cfgs.splice(getFoPosById(id), 1, el)
        else
            settings.fo.cfgs.push(el)

        document.getElementById("fo").replaceChildren(getForecastCfgs())
        changes.push({ path: "fo" })
        setHide("save", (changes.length == 0))
        modalClose()
    }

}
/*ENDIF_ENABLE_PLUGIN_FORECAST*/