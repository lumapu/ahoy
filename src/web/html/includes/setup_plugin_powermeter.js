/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_POWERMETER*/
const pmTypes = [
    [0, "None"]
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP*/
    , [1, "Shelly 3EM (http)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT*/
    , [2, "Shelly 3EM (mqtt)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP*/
    , [3, "Shelly Pro 3EM (http)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_MQTT*/
    , [4, "Shelly Pro 3EM (mqtt)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_MQTT*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_HTTP*/
    , [5, "Shelly Pro 3EM mit Ahoyscript (http)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_HTTP*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_MQTT*/
    , [6, "Shelly Pro 3EM mit Ahoyscript (mqtt)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_MQTT*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_HTTP*/
    , [11, "Tasmota (http)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_HTTP*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_MQTT*/
    , [12, "Tasmota (mqtt)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_MQTT*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_HTTP*/
    , [13, "Tasmota Ottelo mit Tasmota-Scripter (http)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_HTTP*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_MQTT*/
    , [14, "Tasmota Ottelo mit Tasmota-Scripter (mqtt)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_MQTT*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_HTTP*/
    , [15, "Tasmota Ottelo mit TinyC VM (http)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_HTTP*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_MQTT*/
    , [16, "Tasmota Ottelo mit TinyC VM (mqtt)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_MQTT*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP*/
    , [21, "Tibber (http)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM_HTTP*/
    , [22, "Shrdzm (http)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM_HTTP*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_ECOTRACKER_HTTP*/
    , [23, "Ecotracker (http)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_ECOTRACKER_HTTP*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_MQTT*/
    , [240, "Userdefined (mqtt)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_MQTT*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_HTTP*/
    , [241, "Userdefined Json (http)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_HTTP*/
    /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_MQTT*/
    , [242, "Userdefined Json (mqtt)"]
    /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_MQTT*/
]

const pmFields = [
    { key: "enabled", id: "pmCfg_enabled", label: "{#PM_CFG_ENABLED}:", help: "{#PM_HELP_ENABLE}", type: "checkbox", def: false },
    { key: "name", id: "pmCfg_name", label: "{#PM_CFG_NAME}:", type: "text", def: "" },
    { key: "type", id: "pmCfg_type", label: "{#PM_CFG_TYPE}", type: "select", options: pmTypes, attrs: { onchange: function () { hidePmCfgs(this) } }, def: 0 },
    { key: "refresh", id: "pmCfg_refresh", label: "{#PM_CFG_REFRESH}", help: "{#PM_HELP_REFRESH}", type: "number", attrs: { min: "1", max: "30", step: "1" }, def: 5 },
    // The following fields are not stored as entry properties but inside the type specific cfg (see save()).
    { key: "fqdn", id: "pmCfg_url", label: "{#PM_CFG_FQHN}", help: "{#PM_HELP_FQHN}", type: "text", attrs: { maxlength: "200" }, into: "cfg" },
    { key: "topic", id: "pmCfg_topic", label: "{#PM_CFG_TOPIC}", help: "{#PM_HELP_TOPIC}", type: "text", attrs: { maxlength: "200" }, into: "cfg" },
    { key: "user", id: "pmCfg_user", label: "{#PM_CFG_USER}", type: "text", into: "cfg" },
    { key: "pass", id: "pmCfg_pass", label: "{#PM_CFG_PASS}", type: "password", placeholder: "{#PWD_UNCHANGED}", into: "cfg" },
    { key: "node_id", id: "pmCfg_nodeid", label: "{#PM_CFG_NODE_ID}", help: "{#PM_HELP_NODE_ID}", type: "number", attrs: { class: null, min: 0, step: 1 }, into: "cfg" },
    { key: "script_id", id: "pmCfg_scriptid", label: "{#PM_CFG_SCRIPT_ID}", help: "{#PM_HELP_SCRIPT_ID}", type: "text", into: "cfg" }
]

const pmList = new CfgList({
    path: "pm",
    items: () => settings.pm.cfgs,
    nameLabel: "{#PM_CFG_NAME}",
    addLabel: "{#PM_BTN_CFG_ADD}",
    modal: (id) => pmModal(id)
})

function getPowermeterCfgs() {
    return pmList.render()
}

// Options for a select that references a powermeter (consumer, zeroexport).
// current = reference stored in the config (optional). A stored reference that points to no
// selectable powermeter stays visible as "? <id>" instead of silently selecting another one.
function pmOptions(current) {
    const opts = []
    for (const pm of settings.pm.cfgs) {
        if (pm.pos === -1 || undefined === pm.id) // deleted
            continue
        if (pm.enabled == true || pm.id == current)
            opts.push([pm.id, `${pm.id} - ${pm.name}`])
    }
    if (undefined !== current && "" !== current && !opts.some((o) => o[0] == current))
        opts.push([current, "? " + current])
    return opts
}

function hidePmCfgs(e) {
    function change(map, p, v) {
        const configuration = map.get(parseInt(v)) || [1, 0, 0, 0, 0];
        for (var i = 0; i < p.length; i++) {
            hideShow(p[i], configuration[i])
        }
    }

    const opts = ["pmCfg_url", "pmCfg_topic", "pmCfg_user", "pmCfg_pass", "pmCfg_nodeid", "pmCfg_scriptid"]

    const pmMap = new Map([
        // [1, 0, 0, 0, 0, 0] => default
        [0, [0, 0, 0, 0, 0, 0]], // None
        [2, [0, 1, 0, 0, 0, 0]],
        [4, [0, 1, 0, 0, 0, 0]],
        [5, [1, 0, 0, 0, 0, 1]],
        [6, [0, 1, 0, 0, 0, 0]],
        [12, [0, 1, 0, 0, 0, 0]],
        [14, [0, 1, 0, 0, 0, 0]],
        [16, [0, 1, 0, 0, 0, 0]],
        [21, [1, 0, 1, 1, 1, 0]], // fqdn + user + pass + node_id
        [22, [1, 0, 1, 1, 0, 0]] // fqdn + user + pass
    ])

    change(pmMap, opts, e.value)
}

function pmModal(id) {
    const { obj: cfgObj, isNew } = pmList.open(id, CfgList.defaults(pmFields))

    // The dialog works on a copy: the type specific settings (fqdn, topic, ...) are merged into it,
    // the live entry in settings stays untouched until the dialog is saved.
    // cfg is a JSON string when it was created by this page, the backend may deliver an object.
    const obj = Object.assign({ pass: "" }, cfgObj)
    if (obj.cfg)
        Object.assign(obj, ("string" === typeof obj.cfg) ? JSON.parse(obj.cfg) : obj.cfg)

    const html = ml("div", {}, [
        ...CfgList.rows(pmFields, obj),
        CfgList.footer(() => save(), decode(isNew ? "{#BTN_ADD}" : "{#BTN_CLOSE}"))
    ]);

    modal("{#PM_BTN_CFG_EDIT}: " + obj.name, html)
    hidePmCfgs(document.getElementById("pmCfg_type"))

    let passTouched = false
    document.getElementById("pmCfg_pass").addEventListener("input", () => { passTouched = true })

    function save() {
        let res = {};
        for (const f of pmFields.filter((f) => "cfg" === f.into)) {
            const element = document.getElementById(f.id);
            if ("pass" === f.key) {
                if (passTouched)
                    res.pass = element.value.trim(); // empty string = delete the stored password
                continue;
            }
            if (element && element.value !== undefined && element.value.trim() !== "") {
                let val = element.value.trim();
                if (f.key === "node_id")
                    val = Number(val);

                res[f.key] = val;
            }
        }

        const el = CfgList.entry(obj, pmFields)
        el.cfg = JSON.stringify(res)
        pmList.commit(el, isNew)
    }
}
/*ENDIF_ENABLE_PLUGIN_POWERMETER*/
