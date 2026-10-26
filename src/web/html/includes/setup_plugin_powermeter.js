/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_POWERMETER*/
function getPowermeterCfgs() {
    let list = settings.pm.cfgs
    let html = []

    if (list.length) {
        html.push(
            ml("div", { class: "row my-3" }, [
                ml("div", { class: "col-1" }),
                ml("div", { class: "col-4 bold" }, "{#PM_CFG_NAME}"),
                ml("div", { class: "col-7" })
            ])
        )
    }

    if (undefined !== list) {
        if (list.length) {
            let pos = -1
            for (el of list) {
                pos++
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
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-id": el.id, style: "fill: var(--fg); cursor: pointer", onclick: function () { pmModal(this.dataset.id) } }, getSvgPathes(iconGear)),
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-2", width: 20, height: 20, "data-pos": pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.pm.cfgs, parseInt(this.dataset.pos), "down", "pm", getPowermeterCfgs) } }, getSvgPathes(iconExpand)),
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-pos": pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.pm.cfgs, parseInt(this.dataset.pos), "up", "pm", getPowermeterCfgs) } }, getSvgPathes(iconColapse)),
                                mlNs("svg", { viewBox: "0 0 16 16", width: 20, height: 20, "data-pos": el.pos, style: "fill: red; cursor: pointer", onclick: function () { move(settings.pm.cfgs, parseInt(this.dataset.pos), "del", "pm", getPowermeterCfgs) } }, getSvgPathes(iconDel)),
                            ])
                        ]))
                    ])
                )
            }
        }
    }

    html.push(ml("div", { class: "row my-4", style: "justify-content: space-between" }, [
        ml("div", {}),
        ml("div", {}, ml("input", { type: "button", value: decode("{#PM_BTN_CFG_ADD}"), onclick: () => { pmModal() } }))
    ]))

    return ml("div", { id: "pm" }, html)
}

function pmModal(id) {
    function getPmById(id) {
        for (pm of settings.pm.cfgs) {
            if (pm.id == id)
                return pm
        }
        return undefined
    }

    function getPmPosById(id) {
        let i = 0
        for (pm of settings.pm.cfgs) {
            if (pm.id == id)
                return i
            i++
        }
        return undefined
    }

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

    let obj = {
        enabled: false,
        name: "",
        type: 0,
        refresh: 5,

        isNew: (undefined === id)
    }

    obj.pass = ""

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

    if (undefined === id) {
        let nextId = 0
        for (cfg of settings.pm.cfgs) {
            if (cfg.id >= nextId)
                nextId = cfg.id + 1
        }

        obj.id = nextId
        obj.pos = getNextPos(settings.pm.cfgs)
    } else
        obj = getPmById(id)

    if(obj.cfg)
        Object.assign(obj, JSON.parse(obj.cfg));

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

        ml("div", { class: "row mt-5", style: "justify-content: space-between" }, [
            ml("div", { id: "res" }, ""),
            ml("div", { class: "flex" }, [
                ml("input", { type: "button", value: "{#BTN_CANCEL}", class: "mr-2", onclick: function () { modalClose() } }),
                ml("input", { type: "button", value: decode((undefined === id) ? "{#BTN_ADD}" : "{#BTN_CLOSE}"), onclick: function () { save(obj.id, obj.isNew, obj.pos) } })
            ])
        ])
    ]);

    modal("{#PM_BTN_CFG_EDIT}: " + obj.name, html)
    hidePmCfgs(document.getElementById("pmCfg_type"))

    function save(id, isNew, pos) {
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
            if (element && element.value !== undefined && element.value.trim() !== "") {
                let val = element.value.trim();
                if (key === "node_id")
                    val = Number(val);

                res[key] = val;
            }
        });

        let el = {
            id: id,
            pos: pos,
            modified: true,
            enabled: get("pmCfg_enabled"),
            name: get("pmCfg_name"),

            type: get("pmCfg_type"),
            refresh: get("pmCfg_refresh"),
            cfg: JSON.stringify(res)
        }

        if (!isNew)
            settings.pm.cfgs.splice(getPmPosById(id), 1, el)
        else
            settings.pm.cfgs.push(el)

        document.getElementById("pm").replaceChildren(getPowermeterCfgs())
        changes.push({ path: "pm" })
        setHide("save", (changes.length == 0))
        modalClose()
    }
}
/*ENDIF_ENABLE_PLUGIN_POWERMETER*/