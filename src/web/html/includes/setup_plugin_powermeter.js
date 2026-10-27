/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_POWERMETER*/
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

function pmModal(id) {
    const pmTypes = [
        [0, "None"]
        /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY*/
        , [1, "Shelly 3EM (http)"]
        , [2, "Shelly 3EM (mqtt)"]
        , [3, "Shelly Pro 3EM (http)"]
        , [4, "Shelly Pro 3EM (mqtt)"]
        , [5, "Shelly Pro 3EM mit Ahoyscript (http)"]
        , [6, "Shelly Pro 3EM mit Ahoyscript (mqtt)"]
        /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY*/
        /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA*/
        , [11, "Tasmota (http)"]
        , [12, "Tasmota (mqtt)"]
        , [13, "Tasmota Ottelo mit Tasmota-Scripter (http)"]
        , [14, "Tasmota Ottelo mit Tasmota-Scripter (mqtt)"]
        , [15, "Tasmota Ottelo mit TinyC VM (http)"]
        , [16, "Tasmota Ottelo mit TinyC VM (mqtt)"]
        /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA*/
        /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER*/
        , [21, "Tibber (http)"]
        /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER*/
        /*IF_ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM*/
        , [22, "Shrdzm (http)"]
        /*ENDIF_ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM*/
        , [23, "Ecotracker (http)"]
        , [240, "Userdefined (mqtt)"]
        , [241, "Userdefined Json (http)"]
        , [242, "Userdefined Json (mqtt)"]
    ]

    function hidePmCfgs(e) {
        function change(map, p, v) {
            const configuration = map.get(parseInt(v)) || [1, 0, 0, 0, 0];
            for (var i = 0; i < p.length; i++) {
                hideShow(p[i], configuration[i])
            }
        }

        const opts = ["pmCfg_url", "pmCfg_topic", "pmCfg_user", "pmCfg_pass", "pmCfg_nodeid"]

        const pmMap = new Map([
            // [1, 0, 0, 0, 0] => default
            [0, [0, 0, 0, 0, 0]], // None
            [2, [0, 1, 0, 0, 0]],
            [4, [0, 1, 0, 0, 0]],
            [6, [0, 1, 0, 0, 0]],
            [12, [0, 1, 0, 0, 0]],
            [14, [0, 1, 0, 0, 0]],
            [16, [0, 1, 0, 0, 0]],
            [21, [1, 1, 1, 1, 1]]
        ])

        change(pmMap, opts, e.value)
    }

    const { obj: cfgObj, isNew } = pmList.open(id, {
        enabled: false,
        name: "",
        type: 0,
        refresh: 5
    })

    // The dialog works on a copy: the type specific settings (fqdn, topic, ...) are merged into it,
    // the live entry in settings stays untouched until the dialog is saved.
    // cfg is a JSON string when it was created by this page, the backend may deliver an object.
    const obj = Object.assign({ pass: "" }, cfgObj)
    if (obj.cfg)
        Object.assign(obj, ("string" === typeof obj.cfg) ? JSON.parse(obj.cfg) : obj.cfg)

    var html = ml("div", {}, [
        divRow("{#PM_CFG_ENABLED}:", checkbox("pmCfg_enabled", "", obj.enabled)),
        divRow("{#PM_CFG_NAME}:", ml("input", { id: "pmCfg_name", class: "text", type: "text", value: obj.name }, null)),

        divRow("{#PM_CFG_TYPE}", select(null, obj.type, pmTypes, { id: "pmCfg_type", onchange: function () { hidePmCfgs(this) } })),
        divRow("{#PM_CFG_REFRESH}", ml("input", { id: "pmCfg_refresh", class: "text", type: "number", min: "1", max: "30", step: "1", value: obj.refresh }, null)),
        divRow("{#PM_CFG_URL}", ml("input", { id: "pmCfg_url", class: "text", type: "text", value: obj.fqdn, maxlength: "200" }, null)),
        divRow("{#PM_CFG_TOPIC}", ml("input", { id: "pmCfg_topic", class: "text", type: "text", value: obj.topic, maxlength: "200" }, null)),
        divRow("{#PM_CFG_USER}", ml("input", { id: "pmCfg_user", class: "text", type: "text", value: obj.user }, null)),
        divRow("{#PM_CFG_PASS}", inputPwd({ id: "pmCfg_pass", placeholder: decode("{#PWD_UNCHANGED}") })),
        divRow("{#PM_CFG_NODE_ID}", ml("input", { id: "pmCfg_nodeid", type: "number", min: 0, step: 1, value: obj.node_id })),

        CfgList.footer(() => save(), decode(isNew ? "{#BTN_ADD}" : "{#BTN_CLOSE}"))
    ]);

    modal("{#PM_BTN_CFG_EDIT}: " + obj.name, html)
    hidePmCfgs(document.getElementById("pmCfg_type"))

    // The password is never sent to the browser. It is only sent back when the user touched the field:
    // typed text sets it, a field that was emptied again deletes it. Untouched = key is not sent,
    // the backend keeps the stored password.
    let passTouched = false
    document.getElementById("pmCfg_pass").addEventListener("input", () => { passTouched = true })

    function save() {
        const keyMapping = {
            "pmCfg_url": "fqdn",
            "pmCfg_topic": "topic",
            "pmCfg_user": "user",
            "pmCfg_pass": "pass",
            "pmCfg_nodeid": "node_id"
        };

        let res = {};
        Object.entries(keyMapping).forEach(([domId, key]) => {
            const element = document.getElementById(domId);
            if (key === "pass") {
                if (passTouched)
                    res.pass = element.value.trim(); // empty string = delete the stored password
                return;
            }
            if (element && element.value !== undefined && element.value.trim() !== "") {
                let val = element.value.trim();
                if (key === "node_id")
                    val = Number(val);

                res[key] = val;
            }
        });

        pmList.commit({
            id: obj.id,
            pos: obj.pos,
            modified: true,
            enabled: get("pmCfg_enabled"),
            name: get("pmCfg_name"),

            type: get("pmCfg_type"),
            refresh: get("pmCfg_refresh"),
            cfg: JSON.stringify(res)
        }, isNew)
    }
}
/*ENDIF_ENABLE_PLUGIN_POWERMETER*/
