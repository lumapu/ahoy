/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_BATTERY*/
const batTypes = [
    [0, "None"]
    /*IF_ENABLE_PLUGIN_BATTERY_TYPE_HOYMILES*/
    , [1, "Hoymiles PV Input"]
    /*ENDIF_ENABLE_PLUGIN_BATTERY_TYPE_HOYMILES*/
    /*IF_ENABLE_PLUGIN_BATTERY_TYPE_MQTT*/
    , [2, "MQTT U"]
    , [3, "MQTT SoC"]
    /*ENDIF_ENABLE_PLUGIN_BATTERY_TYPE_MQTT*/
]

const batFields = [
    ...CfgList.tab("{#BAT_CFG_TAB_GENERAL}", [
        { key: "enabled", id: "batCfg_enabled", label: "{#BAT_CFG_ENABLED}:", type: "checkbox", def: false },
        { key: "name", id: "batCfg_name", label: "{#BAT_CFG_NAME}:", type: "text", def: "" }
    ]),
    ...CfgList.tab("{#BAT_CFG_TAB_PROPERTIES}", [
        // TODO: hide unused elements depending on the type ... wait until all types are available
        { key: "type", id: "batCfg_type", label: "{#BAT_CFG_TYPE}:", type: "select", options: batTypes, def: 0 },
        { key: "ivId", id: "batCfg_ivId", label: "{#BAT_CFG_IV_ID}", type: "select", options: (o) => ivOptions(o.ivId), parse: Number },
        { key: "topicSoC", id: "batCfg_TopicSoC", label: "{#BAT_CFG_TOPIC_SOC}", type: "text", def: "" },
        { key: "topicU", id: "batCfg_TopicU", label: "{#BAT_CFG_TOPIC_U}", type: "text", def: "" },
        { key: "topicP", id: "batCfg_TopicP", label: "{#BAT_CFG_TOPIC_P}", type: "text", def: "" },
        { key: "limitOn", id: "batCfg_LimitOn", label: "{#BAT_CFG_LIMITON}", type: "number", attrs: { min: "0", max: "100", step: "0.01" }, def: 100 },
        { key: "limitOff", id: "batCfg_LimitOff", label: "{#BAT_CFG_LIMITOFF}", type: "number", attrs: { min: "0", max: "100", step: "0.01" }, def: 0 }
    ])
]

const batList = new CfgList({
    path: "bat",
    items: () => settings.bat.cfgs,
    nameLabel: "{#BAT_CFG_NAME}",
    addLabel: "{#BAT_BTN_CFG_ADD}",
    modal: (id) => batModal(id)
})

function getBatteryCfgs() {
    return batList.render()
}

function batModal(id) {
    batList.edit(id, batFields, { title: "{#BAT_BTN_CFG_EDIT}" })
}
/*ENDIF_ENABLE_PLUGIN_BATTERY*/
