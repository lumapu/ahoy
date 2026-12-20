/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_CONSUMER*/
const conPmTargets = [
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

const conFields = [
    ...CfgList.tab("{#CON_CFG_TAB_GENERAL}", [
        { key: "enabled", id: "conCfg_enabled", label: "{#CON_CFG_ENABLED}:", type: "checkbox", def: false },
        { key: "name", id: "conCfg_name", label: "{#CON_CFG_NAME}:", type: "text", def: "" }
    ]),
    ...CfgList.tab("{#CON_GROUP_TAB_POWERMETER}", [
        { key: "pmId", id: "conCfg_pmId", label: "{#CON_GROUP_TAB_POWERMETER_ID}", type: "select", options: (o) => pmOptions(o.pmId) },
        { key: "pmTarget", id: "conCfg_pmTarget", label: "{#CON_GROUP_TAB_POWERMETER_TARGET}", type: "select", options: conPmTargets, def: 0 }
    ]),
    ...CfgList.tab("{#CON_CFG_TAB_PROPERTIES}", [
        // TODO: hide unused elements when not needed ... wait until all elements are available
        { key: "type", id: "conCfg_type", label: "{#CON_CFG_TYPE}:", type: "select", options: conTypes, def: 0 },
        { key: "refresh", id: "conCfg_refresh", label: "{#CON_CFG_REFRESH}:", type: "number", attrs: { min: "1", max: "30", step: "1" }, def: 5 }
    ]),
    // The cost and power fields are not stored yet (save: false), the backend has no fields for them.
    ...CfgList.tab("{#CON_CFG_TAB_PROPERTIES_COST}", [
        { key: "costEnabled", id: "conCfg_costEnabled", label: "{#CON_CFG_COST_ENABLED}:", type: "checkbox", save: false },
        { key: "costOpt", id: "conCfg_costOpt", label: "{#CON_CFG_COST_OPT}:", type: "checkbox", save: false },
        { key: "costMin", id: "conCfg_costMin", label: "{#CON_CFG_COST_MIN}:", type: "number", attrs: { min: "-0.80", max: "0.80", step: "0.01" }, save: false },
        { key: "costMax", id: "conCfg_costMax", label: "{#CON_CFG_COST_MAX}:", type: "number", attrs: { min: "-0.80", max: "0.80", step: "0.01" }, save: false }
    ]),
    ...CfgList.tab("{#CON_CFG_TAB_PROPERTIES_POWER}", [
        { key: "powerEnabled", id: "conCfg_powerEnabled", label: "{#CON_CFG_POWER_ENABLED}:", type: "checkbox", save: false },
        { key: "powerMin", id: "conCfg_powerMin", label: "{#CON_CFG_POWER_MIN}:", type: "number", attrs: { min: "-0.80", max: "0.80", step: "0.01" }, save: false },
        { key: "powerMax", id: "conCfg_powerMax", label: "{#CON_CFG_POWER_MAX}:", type: "number", attrs: { min: "-0.80", max: "0.80", step: "0.01" }, save: false }
    ]),
    ...CfgList.tab("{#CON_CFG_TAB_PROPERTIES_STATE}", [
        { key: "urlState", id: "conCfg_urlState", label: "{#CON_CFG_URLSTATE}:", type: "text", def: "" },
        { key: "jsonPathState", id: "conCfg_jsonPathState", label: "{#CON_CFG_JSONPATHSTATE}:", type: "text", def: "" },
        { key: "jsonPathPercent", id: "conCfg_jsonPathPercent", label: "{#CON_CFG_JSONPATHPERCENT}:", type: "text", def: "" },
        { key: "jsonPathPower", id: "conCfg_jsonPathPower", label: "{#CON_CFG_JSONPATHPOWER}:", type: "text", def: "" }
    ]),
    ...CfgList.tab("{#CON_CFG_TAB_PROPERTIES_SET}", [
        { key: "urlSet", id: "conCfg_urlSet", label: "{#CON_CFG_URLSET}:", type: "text", def: "" },
        { key: "varState", id: "conCfg_varState", label: "{#CON_CFG_VARSTATE}:", type: "text", def: 0 },
        { key: "varPercent", id: "conCfg_varPercent", label: "{#CON_CFG_VARPERCENT}:", type: "text", def: 0 }
    ]),
    // empty tab
    ...CfgList.tab("{#CON_CFG_TAB_ADVAMCED}", [
        { type: "custom", render: () => [] }
    ])
]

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
    conList.edit(id, conFields, { title: "{#CON_BTN_CFG_EDIT}", newLabel: "{#BTN_SAVE}" })
}
/*ENDIF_ENABLE_PLUGIN_CONSUMER*/
