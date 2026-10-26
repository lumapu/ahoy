/*IF_ENABLE_PLUGIN_BATTERY*/
function getBatteryCfgs() {
    let list = settings.bat.cfgs
    let html = []

    if (list.length) {
        html.push(
            ml("div", { class: "row my-3" }, [
                ml("div", { class: "col-1" }),
                ml("div", { class: "col-4 bold" }, "{#BAT_CFG_NAME}"),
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
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-id": el.id, style: "fill: var(--fg); cursor: pointer", onclick: function () { batModal(this.dataset.id) } }, getSvgPathes(iconGear)),
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-2", width: 20, height: 20, "data-pos": el.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.bat.cfgs, parseInt(this.dataset.pos), "down", "bat", getBatteryCfgs) } }, getSvgPathes(iconExpand)),
                                mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-pos": el.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.bat.cfgs, parseInt(this.dataset.pos), "up", "bat", getBatteryCfgs) } }, getSvgPathes(iconColapse)),
                                mlNs("svg", { viewBox: "0 0 16 16", width: 20, height: 20, "data-pos": el.pos, style: "fill: red; cursor: pointer", onclick: function () { move(settings.bat.cfgs, parseInt(this.dataset.pos), "del", "bat", getBatteryCfgs) } }, getSvgPathes(iconDel)),
                            ])
                        ]))
                    ])
                )
            }
        }
    }

    html.push(ml("div", { class: "row my-4", style: "justify-content: space-between" }, [
        ml("div", {}),
        ml("div", {}, ml("input", { type: "button", value: decode("{#BAT_BTN_CFG_ADD}"), onclick: () => { batModal() } }))
    ]))

    return ml("div", { id: "bat" }, html)
}

function batModal(id) {

    function getBatById(id) {
        for (bat of settings.bat.cfgs) {
            if (bat.id == id)
                return bat
        }
        return undefined
    }

    function getBatPosById(id) {
        let i = 0
        for (bat of settings.bat.cfgs) {
            if (bat.id == id)
                return i
            i++
        }
        return undefined
    }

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

    let obj = {
        //id: 0,
        enabled: false,
        name: "",
        type: 0,
        ivId: 0,
        topicSoC: "",
        topicU: "",
        topicP: "",
        limitOn: 100,
        limitOff: 0,
        isNew: (undefined === id)
    }

    if (undefined === id) {
        let nextId = 0
        for (cfg of settings.bat.cfgs) {
            if (cfg.id >= nextId)
                nextId = cfg.id + 1
        }

        obj.id = nextId
        obj.pos = getNextPos(settings.bat.cfgs)
    } else {
        obj = getBatById(id)
    }

    var html = ml("div", {}, [
        tabs(["{#BAT_CFG_TAB_GENERAL}", "{#BAT_CFG_TAB_PROPERTIES}"]),
        // General
        ml("div", { id: "div{#BAT_CFG_TAB_GENERAL}", class: "tab-content" }, [
            // enabled
            divRow("{#BAT_CFG_ENABLED}:",
                checkbox("batCfg_enabled", "", obj.enabled)
            ),
            // name
            divRow("{#BAT_CFG_NAME}:",
                ml("input", { id: "batCfg_name", class: "text", type: "text", value: obj.name }, null)
            ),
        ]),
        // Properties
        ml("div", { id: "div{#BAT_CFG_TAB_PROPERTIES}", class: "tab-content hide" }, [
            // type
            divRow("{#BAT_CFG_TYPE}:",
                select(null, obj.type, batTypes, { id: "batCfg_type" })
                //                            select(null, obj.type, pmTypes, {id: "pmCfg_type", onchange: function() {hidePmTypeSettings(this)}})
                // TODO: überflüssige Elemente ausblenden wenn nicht benötigt ... warten bis alle Elemente vorhanden sind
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

    modal("{#BAT_BTN_CFG_EDIT}: " + obj.name, html)

    function save(id, isNew, pos) {
        let el = {
            // General
            id: id,
            pos: pos,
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
        }

        if (!isNew)
            settings.bat.cfgs.splice(getBatPosById(id), 1, el)
        else
            settings.bat.cfgs.push(el)

        document.getElementById("bat").replaceChildren(getBatteryCfgs())
        changes.push({ path: "bat" })
        setHide("save", (changes.length == 0))
        modalClose()
    }
}
/*ENDIF_ENABLE_PLUGIN_BATTERY*/