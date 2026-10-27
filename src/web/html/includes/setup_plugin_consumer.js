/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_CONSUMER*/
const conList = new CfgList({
    path: "con",
    items: () => settings.con.cfgs,
    nameLabel: "{#CON_CFG_NAME}",
    addLabel: "{#CON_BTN_CFG_ADD}",
    modal: (id) => conModal(id)
})

function getConsumerCfgs() {
    return conList.render()
}

function conModal(id) {
    let pmId = []
    for (const pm of settings.pm.cfgs) {
        if (pm.enabled != true) continue;
        if (pm.id !== undefined && pm.name) {
            pmId.push([
                pm.id,
                `${pm.id} - ${pm.name}`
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

    const { obj, isNew } = conList.open(id, {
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
        varPercent: 0
    })

    var html = CfgList.tabbedBody([
        ["{#CON_CFG_TAB_GENERAL}", [
            // enabled
            divRow("{#CON_CFG_ENABLED}:",
                checkbox("conCfg_enabled", "", obj.enabled)
            ),
            // name
            divRow("{#CON_CFG_NAME}:",
                ml("input", { id: "conCfg_name", class: "text", type: "text", value: obj.name }, null)
            ),
        ]],
        ["{#CON_GROUP_TAB_POWERMETER}", [
            // pmId
            divRow("{#CON_GROUP_TAB_POWERMETER_ID}",
                select(null, obj.pmId, pmId, { id: "conCfg_pmId" })
            ),
            // pmTarget
            divRow("{#CON_GROUP_TAB_POWERMETER_TARGET}",
                select(null, obj.pmTarget, pmTarget, { id: "conCfg_pmTarget" })
            ),
        ]],
        ["{#CON_CFG_TAB_PROPERTIES}", [
            // type
            divRow("{#CON_CFG_TYPE}:",
                select(null, obj.type, conTypes, { id: "conCfg_type" })
                // TODO: hide unused elements when not needed ... wait until all elements are available
            ),
            // refresh
            divRow("{#CON_CFG_REFRESH}:",
                ml("input", { id: "conCfg_refresh", class: "text", type: "number", min: "1", max: "30", step: "1", value: obj.refresh }, null)
            ),
        ]],
        ["{#CON_CFG_TAB_PROPERTIES_COST}", [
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
        ]],
        ["{#CON_CFG_TAB_PROPERTIES_POWER}", [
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
        ]],
        ["{#CON_CFG_TAB_PROPERTIES_STATE}", [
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
        ]],
        ["{#CON_CFG_TAB_PROPERTIES_SET}", [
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
        ]],
        ["{#CON_CFG_TAB_ADVAMCED}", []]
    ], CfgList.footer(() => save(), decode(isNew ? "{#BTN_SAVE}" : "{#BTN_CLOSE}")))

    modal("{#CON_BTN_CFG_EDIT}: " + obj.name, html)

    function save() {
        conList.commit({
            // General
            id: obj.id,
            pos: obj.pos,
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
        }, isNew)
    }
}
/*ENDIF_ENABLE_PLUGIN_CONSUMER*/
