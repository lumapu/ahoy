/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_CONSUMER*/
function getConsumerCfgs() {
    let list = settings.con.cfgs
    let html = []

    if (list.length) {
        html.push(
            ml("div", { class: "row my-3" }, [
                ml("div", { class: "col-1" }),
                ml("div", { class: "col-4" }, "{#CON_CFG_NAME}"),
                ml("div", { class: "col-7 col-sm-2 bold h-c" })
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
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-id": el.id, style: "fill: var(--fg); cursor: pointer", onclick: function () { conModal(this.dataset.id) } }, getSvgPathes(iconGear)),
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-2", width: 20, height: 20, "data-pos": el.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.con.cfgs, parseInt(this.dataset.pos), "down", "con", getConsumerCfgs) } }, getSvgPathes(iconExpand)),
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-pos": el.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.con.cfgs, parseInt(this.dataset.pos), "up", "con", getConsumerCfgs) } }, getSvgPathes(iconColapse)),
                                mlNs("svg", { viewBox: "0 0 16 16", width: 20, height: 20, "data-pos": el.pos, style: "fill: red; cursor: pointer", onclick: function () { move(settings.con.cfgs, parseInt(this.dataset.pos), "del", "con", getConsumerCfgs) } }, getSvgPathes(iconDel)),
                            ])
                        ]))
                    ])
                )
            }
        }
    }

    html.push(ml("div", { class: "row my-4", style: "justify-content: space-between" }, [
        ml("div", {}),
        ml("div", {}, ml("input", { type: "button", value: decode("{#CON_BTN_CFG_ADD}"), onclick: () => { conModal() } }))
    ]))

    return ml("div", { id: "con" }, html)
}

function conModal(id) {
    function getConById(id) {
        for (con of settings.con.cfgs) {
            if (con.id == id)
                return con
        }
        return undefined
    }

    function getConPosById(id) {
        let i = 0
        for (con of settings.con.cfgs) {
            if (con.id == id)
                return i
            i++
        }
        return undefined
    }

    let pmId = []
    for (var i = 0; i < settings.pm.cfgs.length; i++) {
        if (settings.pm.cfgs[i].enabled != true) continue;
        if (settings.pm.cfgs[i].id !== undefined && settings.pm.cfgs[i].name) {
            pmId.push([
                settings.pm.cfgs[i].id,
                `${settings.pm.cfgs[i].id} - ${settings.pm.cfgs[i].name}`
            ]);
        }
    }

    const pmTarget = [
        [0, "Sum"],
        [1, "L1"],
        [2, "L2"],
        [3, "L3"],
    ]

    const conTypes = [
        [0, "None"]
        /*IF_ENABLE_PLUGIN_CONSUMER_TYPE_SHELLY*/
        , [1, "Shelly"]
        /*ENDIF_ENABLE_PLUGIN_CONSUMER_TYPE_SHELLY*/
    ]

    let obj = {
        // General
        enabled: false,
        name: "",
        // Powermeter
        pmId: 0,
        pmTarget: 0,
        // Properties
        type: 0,
        refresh: 5,
        // Properties State
        urlState: "",
        jsonPathState: "",
        jsonPathPercent: "",
        jsonPathPower: "",
        // Properties Set
        urlSet: "",
        varState: 0,
        varPercent: 0,

        isNew: (undefined === id)
    }

    if (undefined === id) {
        let nextId = 0
        for (cfg of settings.con.cfgs) {
            if (cfg.id >= nextId)
                nextId = cfg.id + 1
        }

        obj.id = nextId
        obj.pos = getNextPos(settings.con.cfgs)
    } else {
        obj = getConById(id)
    }

    var html = ml("div", {}, [
        tabs(["{#CON_CFG_TAB_GENERAL}", "{#CON_GROUP_TAB_POWERMETER}", "{#CON_CFG_TAB_PROPERTIES}", "{#CON_CFG_TAB_PROPERTIES_COST}", "{#CON_CFG_TAB_PROPERTIES_POWER}", "{#CON_CFG_TAB_PROPERTIES_STATE}", "{#CON_CFG_TAB_PROPERTIES_SET}", "{#CON_CFG_TAB_ADVAMCED}"]),
        // General
        ml("div", { id: "div{#CON_CFG_TAB_GENERAL}", class: "tab-content" }, [
            // enabled
            divRow("{#CON_CFG_ENABLED}:",
                checkbox("conCfg_enabled", "", obj.enabled)
            ),
            // name
            divRow("{#CON_CFG_NAME}:",
                ml("input", { id: "conCfg_name", class: "text", type: "text", value: obj.name }, null)
            ),
        ]),
        // Powermeter
        ml("div", { id: "div{#CON_GROUP_TAB_POWERMETER}", class: "tab-content hide" }, [
            // pmId
            divRow("{#CON_GROUP_TAB_POWERMETER_ID}",
                select(null, obj.pmId, pmId, { id: "conCfg_pmId" })
            ),
            // pmTarget
            divRow("{#CON_GROUP_TAB_POWERMETER_TARGET}",
                select(null, obj.pmTarget, pmTarget, { id: "conCfg_pmTarget" })
            ),
        ]),
        // Properties
        ml("div", { id: "div{#CON_CFG_TAB_PROPERTIES}", class: "tab-content hide" }, [
            // type
            divRow("{#CON_CFG_TYPE}:",
                select(null, obj.type, conTypes, { id: "conCfg_type" })
                //                            select(null, obj.type, pmTypes, {id: "pmCfg_type", onchange: function() {hidePmTypeSettings(this)}})
                // TODO: überflüssige Elemente ausblenden wenn nicht benötigt ... warten bis alle Elemente vorhanden sind
            ),
            // refresh
            divRow("{#CON_CFG_REFRESH}:",
                ml("input", { id: "conCfg_refresh", class: "text", type: "number", min: "1", max: "30", step: "1", value: obj.refresh }, null)
            ),
        ]),
        // Properties Cost
        ml("div", { id: "div{#CON_CFG_TAB_PROPERTIES_COST}", class: "tab-content hide" }, [
            // costEnabled
            divRow("{#CON_CFG_COST_ENABLED}:",
                checkbox("conCfg_costEnabled", "", obj.costEnabled)
            ),
            // costOpt
            divRow("{#CON_CFG_COST_OPT}:",
                checkbox("conCfg_costOpt", "", obj.costOpt)
            ),
            // costMin
            divRow("{#CON_CFG_COST_MIN}:",
                ml("input", { id: "conCfg_costMin", class: "text", type: "number", min: "-0.80", max: "0.80", step: "0.01", value: obj.costMin }, null)
            ),
            // costMax
            divRow("{#CON_CFG_COST_MAX}:",
                ml("input", { id: "conCfg_costMax", class: "text", type: "number", min: "-0.80", max: "0.80", step: "0.01", value: obj.costMax }, null)
            ),
        ]),
        // Properties Power
        ml("div", { id: "div{#CON_CFG_TAB_PROPERTIES_POWER}", class: "tab-content hide" }, [
            // powerEnabled
            divRow("{#CON_CFG_POWER_ENABLED}:",
                checkbox("conCfg_powerEnabled", "", obj.powerEnabled)
            ),
            // powerMin
            divRow("{#CON_CFG_POWER_MIN}:",
                ml("input", { id: "conCfg_powerMin", class: "text", type: "number", min: "-0.80", max: "0.80", step: "0.01", value: obj.powerMin }, null)
            ),
            // powerMax
            divRow("{#CON_CFG_POWER_MAX}:",
                ml("input", { id: "conCfg_powerMax", class: "text", type: "number", min: "-0.80", max: "0.80", step: "0.01", value: obj.powerMax }, null)
            ),
        ]),
        // Properties State
        ml("div", { id: "div{#CON_CFG_TAB_PROPERTIES_STATE}", class: "tab-content hide" }, [
            // urlState
            divRow("{#CON_CFG_URLSTATE}:",
                ml("input", { id: "conCfg_urlState", class: "text", type: "text", value: obj.urlState }, null)
            ),
            // jsonPathOnOff
            divRow("{#CON_CFG_JSONPATHSTATE}:",
                ml("input", { id: "conCfg_jsonPathState", class: "text", type: "text", value: obj.jsonPathState }, null)
            ),
            // jsonPathPercent
            divRow("{#CON_CFG_JSONPATHPERCENT}:",
                ml("input", { id: "conCfg_jsonPathPercent", class: "text", type: "text", value: obj.jsonPathPercent }, null)
            ),
            // jsonPathPower
            divRow("{#CON_CFG_JSONPATHPOWER}:",
                ml("input", { id: "conCfg_jsonPathPower", class: "text", type: "text", value: obj.jsonPathPower }, null)
            ),
        ]),
        // Properties Set
        ml("div", { id: "div{#CON_CFG_TAB_PROPERTIES_SET}", class: "tab-content hide" }, [
            // urlSet
            divRow("{#CON_CFG_URLSET}:",
                ml("input", { id: "conCfg_urlSet", class: "text", type: "text", value: obj.urlSet }, null)
            ),
            // varState
            divRow("{#CON_CFG_VARSTATE}:",
                ml("input", { id: "conCfg_varState", class: "text", type: "text", value: obj.varState }, null)
            ),
            // varPercent
            divRow("{#CON_CFG_VARPERCENT}:",
                ml("input", { id: "conCfg_varPercent", class: "text", type: "text", value: obj.varPercent }, null)
            ),
        ]),
        // Advanced
        ml("div", { id: "div{#CON_CFG_TAB_ADVAMCED}", class: "tab-content hide" }, [
        ]),
        // Global
        ml("div", { class: "row mt-5", style: "justify-content: space-between" }, [
            ml("div", { id: "res" }, ""),
            ml("div", { class: "flex" }, [
                ml("input", { type: "button", value: "{#BTN_CANCEL}", class: "mr-2", onclick: function () { modalClose() } }),
                ml("input", { type: "button", value: decode((undefined === id) ? "{#BTN_SAVE}" : "{#BTN_CLOSE}"), onclick: function () { save(obj.id, obj.isNew, obj.pos) } })
            ])
        ])
    ]);

    modal("{#CON_BTN_CFG_EDIT}: " + obj.name, html)

    function save(id, isNew, pos) {
        let el = {
            // General
            id: id,
            pos: pos,
            modified: true,
            enabled: get("conCfg_enabled"),
            name: get("conCfg_name"),
            // Powermeter
            pmId: get("conCfg_pmId"),
            pmTarget: get("conCfg_pmTarget"),
            // Properties
            type: get("conCfg_type"),
            refresh: get("conCfg_refresh"),
            // Properties State
            urlState: get("conCfg_urlState"),
            jsonPathState: get("conCfg_jsonPathState"),
            jsonPathPercent: get("conCfg_jsonPathPercent"),
            jsonPathPower: get("conCfg_jsonPathPower"),
            // Properties Set
            urlSet: get("conCfg_urlSet"),
            varState: get("conCfg_varState"),
            varPercent: get("conCfg_varPercent")
        }

        if (!isNew)
            settings.con.cfgs.splice(getConPosById(id), 1, el)
        else
            settings.con.cfgs.push(el)

        document.getElementById("con").replaceChildren(getConsumerCfgs())
        changes.push({ path: "con" })
        setHide("save", (changes.length == 0))
        modalClose()
    }
}
/*ENDIF_ENABLE_PLUGIN_CONSUMER*/