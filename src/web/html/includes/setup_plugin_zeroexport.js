/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_ZEROEXPORT*/
function getZeroexportCfgs() {
    let cfgs = settings.ze.groups
    let html = []

    if (cfgs.length) {
        html.push(
            ml("div", { class: "row my-3" }, [
                ml("div", { class: "col bold" }, "{#ZE_CFG_ID}"),
                ml("div", { class: "col bold" }, "{#ZE_CFG_NAME}"),
                ml("div", { class: "col bold" }, "{#ZE_CFG_STATE}"),
                ml("div", { class: "col-3 bold" }, "{#ZE_CFG_ACTION}"),
            ])
        )
    }

    if (undefined !== cfgs) {
        if (cfgs.length) {
            let id = 0
            for (cfg of cfgs) {
                if (cfg.pos === -1) // deleted
                    continue
                if (undefined === cfg.modified)
                    cfg.modified = false;

                html.push(
                    ml("div", { class: "row my-1 py-2 line" }, [
                        ml("div", { class: "col" }, String(cfg.id)),
                        ml("div", { class: "col" }, cfg.name),
                        ml("div", { class: "col" }, ml("div", { class: "row", style: "justify-content: space-between" }, [
                            badge((settings.ze.enabled && cfg.enabled), ((cfg.enabled) ? "{#ENABLED}" : "{#DISABLED}")),
                            badge((settings.ze.enabled && cfg.enabled && !cfg.sleep), ((!cfg.sleep) ? "{#ACTIVE}" : "{#SLEEP}"))
                        ])),
                        ml("div", { class: "col" }, ml("div", { class: "row", style: "justify-content: space-between" }, ml("div", { class: "flex" }, [
                            mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-pos": cfg.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { zeModal(this.dataset.pos) } }, getSvgPathes(iconGear)),
                            mlNs("svg", { viewBox: "0 0 16 16", class: "mr-2", width: 20, height: 20, "data-pos": cfg.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.ze.groups, parseInt(this.dataset.pos), "down", "ze", getZeroexportCfgs) } }, getSvgPathes(iconExpand)),
                            mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-pos": cfg.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.ze.groups, parseInt(this.dataset.pos), "up", "ze", getZeroexportCfgs) } }, getSvgPathes(iconColapse)),
                            mlNs("svg", { viewBox: "0 0 16 16", width: 20, height: 20, "data-pos": cfg.pos, style: "fill: red; cursor: pointer", onclick: function () { move(settings.ze.groups, parseInt(this.dataset.pos), "del", "ze", getZeroexportCfgs) } }, getSvgPathes(iconDel)),
                        ])))
                    ])
                )
                id++
            }
        }
    }

    html.push(ml("div", { class: "row my-4", style: "justify-content: space-between" }, [
        ml("div", {}),
        ml("div", {}, ml("input", { type: "button", value: decode("{#BTN_ADD}"), onclick: () => { zeModal() } }))
    ]))

    return ml("div", { id: "ze" }, html)
}

function zeModal(pos) {
    function getCfgByPos(pos) {
        for (cfg of settings.ze.groups) {
            if (cfg.pos == pos)
                return cfg
        }
        return undefined
    }

    let pmId = []
    for (var i = 0; i < settings.pm.cfgs.length; i++) {
        if (settings.pm.cfgs[i].enabled != true) continue;
        if (settings.pm.cfgs[i].id !== undefined) {
            pmId.push([
                settings.pm.cfgs[i].id,
                `${settings.pm.cfgs[i].id} - ${settings.pm.cfgs[i].name}`
            ]);
        }
    }

    let pmTarget = [
        [0, "Sum"],
        [1, "L1"],
        [2, "L2"],
        [3, "L3"],
    ]

    let pmValues = [
        [1, "1"],
        [2, "2"],
        [3, "3"],
        [4, "4"],
        [5, "5"],
    ]

    let pmFunction = [
        [0, "getPower"],
        [1, "getPowerMin"],
        [2, "getPowerMax"],
        [3, "getPowerAvg"],
    ]

    let batIds = []
    // for (var i = 0; i < settings.bat.cfgs.length; i++) {
    //     if (settings.bat.cfgs[i].enabled != true) continue;
    //     if (settings.bat.cfgs[i] !== undefined && settings.bat.cfgs[i].name) {
    //         batIds.push([
    //             settings.bat.cfgs[i].id,
    //             `${settings.bat.cfgs[i].id} - ${settings.bat.cfgs[i].name}`
    //         ]);
    //     }
    // }

    let prioFunction = [
        [0, "iv %"],
        [1, "iv order"],
        [2, "bat SoC"],
    ]

    let zeCfg = {}

    if (undefined === pos) {
        zeCfg = {
            id: settings.ze.groups.length,
            enabled: false,
            name: "",
            inverters: []
        }

        zeCfg.pos = getNextPos(settings.ze.groups)
    } else {
        zeCfg = getCfgByPos(pos)
    }

    // Tab
    var html = ml("div", {}, [
        tabs(["{#ZE_CFG_TAB_GENERAL}", "{#ZE_CFG_TAB_POWERMETER}", "{#ZE_CFG_TAB_IV}", "{#ZE_CFG_TAB_BATTERY}", "{#ZE_CFG_TAB_ADVANCED}"]),
        // General
        ml("div", { id: "div{#ZE_CFG_TAB_GENERAL}", class: "tab-content" }, [
            divRow("{#ZE_CFG_TAB_GENERAL_ENABLE}", attachFieldInfo(checkbox("zeCfg_enabled", "", zeCfg.enabled), "{#ZE_HELP_ENABLE}")),
            divRow("{#ZE_CFG_TAB_GENERAL_NAME}", ml("input", { id: "zeCfg_name", class: "text", type: "text", value: zeCfg.name }, null)),
        ]),
        // Powermeter
        ml("div", { id: "div{#ZE_CFG_TAB_POWERMETER}", class: "tab-content hide" }, [
            divRow("{#ZE_CFG_TAB_POWERMETER_ID}", attachFieldInfo(select("zeCfg_pmId", zeCfg.pmId, pmId), "{#ZE_HELP_PM_ID}")),
            divRow("{#ZE_CFG_TAB_POWERMETER_TARGET}", attachFieldInfo(select("zeCfg_pmTarget", zeCfg.pmTarget, pmTarget), "{#ZE_HELP_PM_TARGET}")),
            divRow("{#ZE_CFG_TAB_POWERMETER_VALUES}", attachFieldInfo(select("zeCfg_pmValues", zeCfg.pmValues, pmValues), "{#ZE_HELP_PM_VALUES}")),
            divRow("{#ZE_CFG_TAB_POWERMETER_FUNCTION}", attachFieldInfo(select("zeCfg_pmFunction", zeCfg.pmFunction, pmFunction), "{#ZE_HELP_PM_FUNCTION}")),
        ]),
        // Inverter
        ml("div", { id: "div{#ZE_CFG_TAB_IV}", class: "tab-content hide" }, [
            ml("div", { id: "ivLines" }, zeGetIvList(zeCfg.pos)),
            ml("div", { class: "row my-3" }, ml("div", { class: "col" }, ml("input", {
                type: "button", value: decode("{#BTN_ADD}"), "data-pos": zeCfg.pos, onclick: function () {
                    if (settings.dtu.iv.length > 0)
                        document.getElementById("ivLines").replaceChildren(zeGetIvList(this.dataset.pos, true))
                }
            })))
        ]),
        // Battery
        ml("div", { id: "div{#ZE_CFG_TAB_BATTERY}", class: "tab-content hide" }, [
            divRow("{#ZE_CFG_TAB_BATTERY_ENABLED}", attachFieldInfo(checkbox("zeCfg_batEnabled", "", zeCfg.batEnabled), "{#ZE_HELP_BATTERY}")),
            divRow("{#ZE_CFG_TAB_BATTERY_ID}", select(null, zeCfg.batId, batIds, { id: "zeCfg_batId" })),
        ]),
        // Advanced
        ml("div", { id: "div{#ZE_CFG_TAB_ADVANCED}", class: "tab-content hide" }, [
            divRow("{#ZE_CFG_TAB_ADVANCED_SETPOINT}", attachFieldInfo(ml("input", { id: "setPoint", class: "text", type: "number", min: "-32768", max: "32767", step: "1", value: zeCfg.setPoint }, null), "{#ZE_HELP_SETPOINT}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_MINIMUM}", attachFieldInfo(checkbox("minimum", "", zeCfg.minimum), "{#ZE_HELP_MINIMUM}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_POWERTOLERANCE}", attachFieldInfo(ml("input", { id: "powerTolerance", class: "text", type: "number", min: "0", max: "255", value: zeCfg.powerTolerance }, null), "{#ZE_HELP_TOLERANCE}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_POWERMAX}", attachFieldInfo(ml("input", { id: "powerMax", class: "text", type: "number", min: "0", max: "65535", value: zeCfg.powerMax }, null), "{#ZE_HELP_POWERMAX}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_KP}", attachFieldInfo(ml("input", { id: "Kp", class: "text", type: "number", min: "0", max: "100", step: "1", value: zeCfg.Kp }, null), "{#ZE_HELP_KP}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_KI}", attachFieldInfo(ml("input", { id: "Ki", class: "text", type: "number", min: "0", max: "100", step: "1", value: zeCfg.Ki }, null), "{#ZE_HELP_KI}")),
            // ml("input", {id: "Ki", class: "text", type: "hidden", min: "0", max: "100", step: "1", value: zeCfg.Ki}, null),
            divRow("{#ZE_CFG_TAB_ADVANCED_KD}", attachFieldInfo(ml("input", { id: "Kd", class: "text", type: "number", min: "0", max: "100", step: "1", value: zeCfg.Kd }, null), "{#ZE_HELP_KD}")),
            // ml("input", {id: "Kd", class: "text", type: "hidden", min: "0", max: "100", step: "1", value: zeCfg.Kd}, null),
            divRow("{#ZE_CFG_TAB_ADVANCED_PRIORITY}", attachFieldInfo(select("zeCfg_prioFunction", zeCfg.prioFunction, prioFunction), "{#ZE_HELP_PRIORITY}")),
        ]),
        // Global
        ml("div", { class: "row mt-5", style: "justify-content: space-between" }, [
            ml("div", { id: "res" }, ""),
            ml("div", { class: "flex" }, [
                ml("input", { type: "button", value: "{#BTN_CANCEL}", class: "mr-2", onclick: function () { modalClose() } }),
                ml("input", { type: "button", value: decode((undefined === pos) ? "{#BTN_SAVE}" : "{#BTN_CLOSE}"), onclick: function () { save(zeCfg.id, zeCfg.pos) } })
            ])
        ])
    ]);

    modal("{#BTN_EDIT}: " + zeCfg.name, html);

    //                hidePmTypeSettings(document.getElementById("pm_type"));
    //hideBattCfg(document.getElementById("batCfg"));

    function save(id, pos) {
        let cfg = {
            id: id,
            pos: pos,
            modified: true,
            enabled: get("zeCfg_enabled"),
            name: get("zeCfg_name"),

            pmId: get("zeCfg_pmId"),
            pmTarget: get("zeCfg_pmTarget"),
            pmValues: get("zeCfg_pmValues"),
            pmFunction: get("zeCfg_pmFunction"),

            inverters: [],

            batEnabled: get("zeCfg_batEnabled"),
            batId: get("zeCfg_batId"),

            setPoint: get("setPoint"),
            minimum: get("minimum"),
            powerTolerance: get("powerTolerance"),
            powerMax: get("powerMax"),
            Kp: get("Kp"),
            Ki: get("Ki"),
            Kd: get("Kd"),
            prioFunction: get("zeCfg_prioFunction")
        }

        if (undefined !== id)
            settings.ze.groups.splice(pos, 1, cfg)
        else
            settings.ze.groups.push(cfg)

        for (var inv = 0; inv < settings.dtu.iv.length; inv++) {
            let invId = get("invId" + inv)
            if (invId >= 0) {
                cfg.inverters[inv] = {
                    enabled: get("invEn" + inv),
                    id: invId,
                    pos: inv,
                    powerMin: get("invPowerMin" + inv),
                    powerMax: get("invPowerMax" + inv),
                    turnOff: get("invTurnOff" + inv),
                    invPmTarget: get("invPmTarget" + inv),
                    invPmNewValues: get("invPmNewValues" + inv),
                    invPmGetPower: get("invPmGetPower" + inv)
                }
            }
        }

        document.getElementById("ze").replaceChildren(getZeroexportCfgs())
        changes.push({ path: "ze" })
        setHide("save", (changes.length == 0))
        modalClose()
    }

    //                function hidePmTypeSettings(e) {
    //                    function change(map, p, v) {
    //                        for(var i = 0; i < p.length; i++) {
    //                            hideShow(p[i], map.get(parseInt(v))[i])
    //                        }
    //                    }
    //
    //
    //                    var opts = ["pm_refresh", "pm_target", "pm_src", "pm_jsonPath", "pm_user", "pm_pass_hide"]
    //                    const optMap = new Map([
    //                        [0,  [0,0,0,0,0,0]], // none
    //                        [1,  [1,1,1,1,0,0]], // Shelly
    //                        [2,  [1,0,1,1,1,1]], // Tasmota
    //                        [3,  [0,0,1,1,0,0]], // MqTT
    //                      //[4,  [1,1,1,1,1,1]], // Hichi
    //                        [5,  [1,1,1,1,1,1]], // Tibber
    //                        [6,  [1,0,1,1,1,1]] // Shrdzm
    //                    ])
    //                    change(optMap, opts, e.value)
    //                }

    function hideBattCfg(e) {
        function change(map, p, v) {
            for (var i = 0; i < p.length; i++) {
                hideShow(p[i], map.get(parseInt(v))[i])
            }
        }

        var opts = ["batTopic", "batLimitOn", "batLimitOff"]
        const optMap = new Map([
            [0, [0, 0, 0]], // None
            [1, [0, 1, 1]], // Inverter U DC
            [2, [1, 1, 1]], // MqTT U
            [3, [1, 1, 1]], // MqTT Soc
        ])
        change(optMap, opts, e.value)
    }
}

function zeGetIvList(zeCfgPos, add = false) {
    let o = { inverters: [] }
    for (let g of settings.ze.groups) {
        if (g.pos == zeCfgPos) {
            o = settings.ze.groups[g.pos]
            // Save
            // TODO: pmTarget Sum, L1, L2, L3
            // TODO: pmNewValues 1-5
            // TODO: pmFunction getPower, getPowerMin, getPowerMax, getPowerAvg, ...
            break
        }
    }

    let nextId = 0
    let idx = 0
    for (let i of o.inverters) {
        if (i.id >= nextId)
            nextId = i.id + 1

        if (undefined === i.pos)
            i.pos = idx
        idx++
    }

    if (add) {
        o.inverters.push({
            id: nextId,
            pos: o.inverters.length,
            enabled: false,
            powerMin: 10,
            powerMax: 600,
            turnOff: false,
            // default
            invPmTarget: 0,
            invPmNewValue: 1,
            invPmGetPower: 1
            // TODO: pmTarget Sum, L1, L2, L3
            // TODO: pmNewValues 1-5
            // TODO: pmFunction getPower, getPowerMin, getPowerMax, getPowerAvg, ...
        })
    }

    let lines = []

    let ivList = []
    let id = 0
    for (iv of settings.dtu.iv) {
        ivList.push([id++, iv.name])
    }

    let invPmTargetList = [
        [0, "Sum"],
        [1, "L1"],
        [2, "L2"],
        [3, "L3"],
    ]

    let invPmGetPowerList = [
        [0, "getPower"],
        [1, "getPowerMin"],
        [2, "getPowerMax"],
        [3, "getPowerAvg"],
    ]

    let ivBatIds = [
        [0, "TODO"],
    ]

    //                lines.push(
    //                    ml("div", {class: "row my-3"}, [
    //                        ml("div", {class: "col-1 bold"}, "{#ZE_CFG_TAB_IV_ID}"),
    //                        ml("div", {class: "col-1 bold"}, "{#ZE_CFG_TAB_IV_ENABLED}"),
    //                        ml("div", {class: "col-4 bold"}, "{#ZE_CFG_TAB_IV_NAME}"),
    //                        ml("div", {class: "col-6 bold"}, "{#ZE_CFG_TAB_IV_PROPERTIES}"),
    //                    ])
    //                )

    let inv = 0
    for (let el of o.inverters) {
        if (el.pos < 0)
            continue

        lines.push(
            ml("div", { class: "row mt-3" }, [
                ml("div", { class: "col" }, [
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col" }, ml("h2", {}, "{#ZE_CFG_TAB_IV_ID} " + String(el.id))),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4" }, "{#ZE_CFG_TAB_IV_ENABLED}"),
                        ml("div", { class: "col-2" }, attachFieldInfo(checkbox("invEn" + inv, "", el.enabled), "{#ZE_HELP_IV_ENABLED}")),
                        ml("div", { class: "col-6" }, ml("div", { style: "justify-content: space-between" }, [
                            ml("div", {}, null),
                            ml("div", { class: "flex", style: "float: right" }, [
                                mlNs("svg", {
                                    viewBox: "0 0 16 16", class: "mr-2", width: 20, height: 20, "data-pos": el.pos, "data-zepos": zeCfgPos, style: "fill: var(--fg); cursor: pointer", onclick: function () {
                                        const zePos = this.dataset.zepos
                                        move(o.inverters, parseInt(this.dataset.pos), "down", "ivLines", () => zeGetIvList(zePos))
                                    }
                                }, getSvgPathes(iconExpand)),
                                mlNs("svg", {
                                    viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-pos": el.pos, "data-zepos": zeCfgPos, style: "fill: var(--fg); cursor: pointer", onclick: function () {
                                        const zePos = this.dataset.zepos
                                        move(o.inverters, parseInt(this.dataset.pos), "up", "ivLines", () => zeGetIvList(zePos))
                                    }
                                }, getSvgPathes(iconColapse)),
                                mlNs("svg", { viewBox: "0 0 16 16", width: 20, height: 20, "data-zepos": zeCfgPos, "data-id": el.id, style: "fill: red; cursor: pointer", onclick: function () { zeIvDel(this.dataset.zepos, this.dataset.id) } }, getSvgPathes(iconDel)),
                            ])
                        ]))
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_NAME}"),
                        ml("div", { class: "col-8" }, attachFieldInfo(select("invId" + inv, el.id, ivList), "{#ZE_HELP_IV_NAME}")),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_POWERMIN}"),
                        ml("div", { class: "col-8" }, attachFieldInfo(ml("input", { id: "invPowerMin" + inv, class: "text", type: "number", min: "0", max: "65535", value: el.powerMin }, null), "{#ZE_HELP_IV_MIN}")),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_POWERMAX}"),
                        ml("div", { class: "col-8" }, attachFieldInfo(ml("input", { id: "invPowerMax" + inv, class: "text", type: "number", min: "0", max: "65535", value: el.powerMax }, null), "{#ZE_HELP_IV_MAX}")),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_TURNOFF}"),
                        ml("div", { class: "col-8" }, attachFieldInfo(checkbox("invTurnOff" + inv, "", el.turnOff), "{#ZE_HELP_IV_TURNOFF}")),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_PMTARGET}"),
                        ml("div", { class: "col-8" }, select("invPmTarget" + inv, el.invPmTarget, invPmTargetList)),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_NEWVALUES}"),
                        ml("div", { class: "col-8" }, ml("input", { id: "invPmNewValues" + inv, class: "text", type: "number", min: "1", max: "5", step: "1", value: el.invPmNewValues }, null)),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_PMFUNCTION}"),
                        ml("div", { class: "col-8" }, select("invPmGetPower" + inv, el.invPmGetPower, invPmGetPowerList)),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_BAT_ENABLED}"),
                        ml("div", { class: "col-8" }, checkbox("ivBatEnabled" + inv, "", el.ivBatEnabled)),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_BAT_ID}"),
                        ml("div", { class: "col-8" }, select("ivBatId" + inv, el.ivBatId, ivBatIds)),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_ACTION}"),
                        ml("div", { class: "col-8" },
                        )
                    ])
                ]),
            ]),
        )
        inv++
    }

    const fragment = document.createDocumentFragment()
    fragment.append(...lines)
    return fragment
}

function zeIvDel(pos, id) {
    let o
    for (let g of settings.ze.groups) {
        if (g.pos == pos) {
            o = settings.ze.groups[g.pos]
            break
        }
    }
    for (let i = 0; i < o.inverters.length; i++) {
        if (o.inverters[i].id == id) {
            o.inverters[i].pos = -1
        }
    }
    document.getElementById("ivLines").replaceChildren(zeGetIvList(pos))
}
/*ENDIF_ENABLE_PLUGIN_ZEROEXPORT*/