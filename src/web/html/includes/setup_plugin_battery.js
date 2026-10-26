/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_BATTERY*/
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
    let batTypes = [
        [0, "None"]
        /*IF_ENABLE_PLUGIN_BATTERY_TYPE_HOYMILES*/
        , [1, "Hoymiles PV Input"]
        /*ENDIF_ENABLE_PLUGIN_BATTERY_TYPE_HOYMILES*/
        /*IF_ENABLE_PLUGIN_BATTERY_TYPE_MQTT*/
        , [2, "MQTT U"]
        , [3, "MQTT SoC"]
        /*ENDIF_ENABLE_PLUGIN_BATTERY_TYPE_MQTT*/
    ]

    let ivIds = []
    for (var i = 0; i < settings.dtu.iv.length; i++) {
        if (settings.dtu.iv[i].en != true) continue;
        if (settings.dtu.iv[i].id !== undefined && settings.dtu.iv[i].name) {
            ivIds.push([
                settings.dtu.iv[i].id,
                `${settings.dtu.iv[i].id} - ${settings.dtu.iv[i].name}`
            ]);
        }
    }

    const { obj, isNew } = batList.open(id, {
        enabled: false,
        name: "",
        type: 0,
        ivId: 0,
        topicSoC: "",
        topicU: "",
        topicP: "",
        limitOn: 100,
        limitOff: 0
    })

    var html = CfgList.tabbedBody([
        ["{#BAT_CFG_TAB_GENERAL}", [
            divRow("{#BAT_CFG_ENABLED}:",
                checkbox("batCfg_enabled", "", obj.enabled)
            ),
            divRow("{#BAT_CFG_NAME}:",
                ml("input", { id: "batCfg_name", class: "text", type: "text", value: obj.name }, null)
            ),
        ]],
        ["{#BAT_CFG_TAB_PROPERTIES}", [
            divRow("{#BAT_CFG_TYPE}:",
                select(null, obj.type, batTypes, { id: "batCfg_type" })
                // TODO: hide unused elements depending on the type ... wait until all types are available
            ),
            divRow("{#BAT_CFG_IV_ID}",
                select(null, obj.ivId, ivIds, { id: "batCfg_ivId" })
            ),
            divRow("{#BAT_CFG_TOPIC_SOC}",
                ml("input", { id: "batCfg_TopicSoC", class: "text", type: "text", value: obj.topicSoC }, null)
            ),
            divRow("{#BAT_CFG_TOPIC_U}",
                ml("input", { id: "batCfg_TopicU", class: "text", type: "text", value: obj.topicU }, null)
            ),
            divRow("{#BAT_CFG_TOPIC_P}",
                ml("input", { id: "batCfg_TopicP", class: "text", type: "text", value: obj.topicP }, null)
            ),
            divRow("{#BAT_CFG_LIMITON}",
                ml("input", { id: "batCfg_LimitOn", class: "text", type: "number", min: "0", max: "100", step: "0.01", value: obj.limitOn }, null)
            ),
            divRow("{#BAT_CFG_LIMITOFF}",
                ml("input", { id: "batCfg_LimitOff", class: "text", type: "number", min: "0", max: "100", step: "0.01", value: obj.limitOff }, null)
            )
        ]]
    ], CfgList.footer(() => save(), decode(isNew ? "{#BTN_ADD}" : "{#BTN_CLOSE}")))

    modal("{#BAT_BTN_CFG_EDIT}: " + obj.name, html)

    function save() {
        batList.commit({
            // General
            id: obj.id,
            pos: obj.pos,
            modified: true,
            enabled: get("batCfg_enabled"),
            name: get("batCfg_name"),
            // Properties
            type: get("batCfg_type"),
            ivId: get("batCfg_ivId"),
            topicSoC: get("batCfg_TopicSoC"),
            topicU: get("batCfg_TopicU"),
            topicP: get("batCfg_TopicP"),
            limitOn: get("batCfg_LimitOn"),
            limitOff: get("batCfg_LimitOff")
        }, isNew)
    }
}
/*ENDIF_ENABLE_PLUGIN_BATTERY*/
