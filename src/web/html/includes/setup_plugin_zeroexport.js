/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_ZEROEXPORT*/
class ZeList extends CfgList {
    headerRow() {
        return ml("div", { class: "row my-3" }, [
            ml("div", { class: "col bold" }, "{#ZE_CFG_ID}"),
            ml("div", { class: "col bold" }, "{#ZE_CFG_NAME}"),
            ml("div", { class: "col bold" }, "{#ZE_CFG_STATE}"),
            ml("div", { class: "col-3 bold" }, "{#ZE_CFG_ACTION}"),
        ])
    }

    itemRow(cfg, index) {
        return ml("div", { class: "row my-1 py-2 line" }, [
            ml("div", { class: "col" }, String(cfg.id)),
            ml("div", { class: "col" }, cfg.name),
            ml("div", { class: "col" }, ml("div", { class: "row", style: "justify-content: space-between" }, [
                badge((settings.ze.enabled && cfg.enabled), ((cfg.enabled) ? "{#ENABLED}" : "{#DISABLED}")),
                badge((settings.ze.enabled && cfg.enabled && !cfg.sleep), ((!cfg.sleep) ? "{#ACTIVE}" : "{#SLEEP}"))
            ])),
            ml("div", { class: "col" }, this.actions(cfg, index, false))
        ])
    }
}

const zeList = new ZeList({
    path: "ze",
    items: () => settings.ze.groups,
    addLabel: "{#BTN_ADD}",
    modal: (id) => zeModal(id)
})

function getZeroexportCfgs() {
    return zeList.render()
}

function zeModal(id) {
    let pmId = []
    for (const pm of settings.pm.cfgs) {
        if (pm.enabled != true) continue;
        if (pm.id !== undefined) {
            pmId.push([
                pm.id,
                `${pm.id} - ${pm.name}`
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

    // TODO: fill with the enabled battery configs (settings.bat.cfgs) as soon as the battery selection is implemented
    let batIds = []

    let prioFunction = [
        [0, "iv %"],
        [1, "iv order"],
        [2, "bat SoC"],
    ]

    const { obj: found, isNew } = zeList.open(id, {
        enabled: false,
        name: "",
        inverters: []
    })

    // The dialog works on a deep copy, so adding, moving or deleting inverter lines does not touch
    // the live entry until the dialog is saved.
    const zeCfg = JSON.parse(JSON.stringify(found))
    if (undefined === zeCfg.inverters)
        zeCfg.inverters = []

    var html = CfgList.tabbedBody([
        ["{#ZE_CFG_TAB_GENERAL}", [
            divRow("{#ZE_CFG_TAB_GENERAL_ENABLE}", attachFieldInfo(checkbox("zeCfg_enabled", "", zeCfg.enabled), "{#ZE_HELP_ENABLE}")),
            divRow("{#ZE_CFG_TAB_GENERAL_NAME}", ml("input", { id: "zeCfg_name", class: "text", type: "text", value: zeCfg.name }, null)),
        ]],
        ["{#ZE_CFG_TAB_POWERMETER}", [
            divRow("{#ZE_CFG_TAB_POWERMETER_ID}", attachFieldInfo(select("zeCfg_pmId", zeCfg.pmId, pmId), "{#ZE_HELP_PM_ID}")),
            divRow("{#ZE_CFG_TAB_POWERMETER_TARGET}", attachFieldInfo(select("zeCfg_pmTarget", zeCfg.pmTarget, pmTarget), "{#ZE_HELP_PM_TARGET}")),
            divRow("{#ZE_CFG_TAB_POWERMETER_VALUES}", attachFieldInfo(select("zeCfg_pmValues", zeCfg.pmValues, pmValues), "{#ZE_HELP_PM_VALUES}")),
            divRow("{#ZE_CFG_TAB_POWERMETER_FUNCTION}", attachFieldInfo(select("zeCfg_pmFunction", zeCfg.pmFunction, pmFunction), "{#ZE_HELP_PM_FUNCTION}")),
        ]],
        ["{#ZE_CFG_TAB_IV}", [
            ml("div", { id: "ivLines" }, zeGetIvList(zeCfg)),
            ml("div", { class: "row my-3" }, ml("div", { class: "col" }, ml("input", {
                type: "button", value: decode("{#BTN_ADD}"), onclick: function () {
                    if (settings.dtu.iv.length > 0)
                        document.getElementById("ivLines").replaceChildren(zeGetIvList(zeCfg, true))
                }
            })))
        ]],
        ["{#ZE_CFG_TAB_BATTERY}", [
            divRow("{#ZE_CFG_TAB_BATTERY_ENABLED}", attachFieldInfo(checkbox("zeCfg_batEnabled", "", zeCfg.batEnabled), "{#ZE_HELP_BATTERY}")),
            divRow("{#ZE_CFG_TAB_BATTERY_ID}", select(null, zeCfg.batId, batIds, { id: "zeCfg_batId" })),
        ]],
        ["{#ZE_CFG_TAB_ADVANCED}", [
            divRow("{#ZE_CFG_TAB_ADVANCED_SETPOINT}", attachFieldInfo(ml("input", { id: "setPoint", class: "text", type: "number", min: "-32768", max: "32767", step: "1", value: zeCfg.setPoint }, null), "{#ZE_HELP_SETPOINT}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_MINIMUM}", attachFieldInfo(checkbox("minimum", "", zeCfg.minimum), "{#ZE_HELP_MINIMUM}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_POWERTOLERANCE}", attachFieldInfo(ml("input", { id: "powerTolerance", class: "text", type: "number", min: "0", max: "255", value: zeCfg.powerTolerance }, null), "{#ZE_HELP_TOLERANCE}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_POWERMAX}", attachFieldInfo(ml("input", { id: "powerMax", class: "text", type: "number", min: "0", max: "65535", value: zeCfg.powerMax }, null), "{#ZE_HELP_POWERMAX}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_KP}", attachFieldInfo(ml("input", { id: "Kp", class: "text", type: "number", min: "0", max: "100", step: "1", value: zeCfg.Kp }, null), "{#ZE_HELP_KP}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_KI}", attachFieldInfo(ml("input", { id: "Ki", class: "text", type: "number", min: "0", max: "100", step: "1", value: zeCfg.Ki }, null), "{#ZE_HELP_KI}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_KD}", attachFieldInfo(ml("input", { id: "Kd", class: "text", type: "number", min: "0", max: "100", step: "1", value: zeCfg.Kd }, null), "{#ZE_HELP_KD}")),
            divRow("{#ZE_CFG_TAB_ADVANCED_PRIORITY}", attachFieldInfo(select("zeCfg_prioFunction", zeCfg.prioFunction, prioFunction), "{#ZE_HELP_PRIORITY}")),
        ]]
    ], CfgList.footer(() => save(), decode(isNew ? "{#BTN_SAVE}" : "{#BTN_CLOSE}")))

    modal("{#BTN_EDIT}: " + zeCfg.name, html);

    function save() {
        const cfg = {
            id: zeCfg.id,
            pos: zeCfg.pos,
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

        // one DOM line per not deleted inverter, numbered 0..n-1 (see zeGetIvList)
        const lines = zeCfg.inverters.filter((el) => el.pos >= 0).length
        for (let inv = 0; inv < lines; inv++) {
            const invId = get("invId" + inv)
            if (invId >= 0) {
                cfg.inverters[inv] = {
                    enabled: get("invEn" + inv),
                    id: Number(invId),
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

        zeList.commit(cfg, isNew)
    }
}

// Inverter lines of one zeroexport group. grp is the working copy of the group, add appends a new line.
function zeGetIvList(grp, add = false) {
    // TODO: pmTarget Sum, L1, L2, L3
    // TODO: pmNewValues 1-5
    // TODO: pmFunction getPower, getPowerMin, getPowerMax, getPowerAvg, ...
    let idx = 0
    for (const i of grp.inverters) {
        if (undefined === i.pos)
            i.pos = idx
        idx++
    }

    if (add) {
        // preselect the first inverter that is not used in this group yet
        const refs = ivOptions().map((o) => o[0])
        const used = grp.inverters.filter((i) => i.pos >= 0).map((i) => i.id)
        const free = refs.find((r) => !used.some((u) => u == r))

        grp.inverters.push({
            id: (undefined !== free) ? free : refs[0],
            pos: grp.inverters.length,
            enabled: false,
            powerMin: 10,
            powerMax: 600,
            turnOff: false,
            // default
            invPmTarget: 0,
            invPmNewValues: 1,
            invPmGetPower: 1
        })
    }

    let lines = []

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

    const refresh = () => document.getElementById("ivLines").replaceChildren(zeGetIvList(grp))

    let inv = 0
    grp.inverters.forEach((el, index) => {
        if (el.pos < 0)
            return

        const mv = (mode) => () => {
            move(grp.inverters, index, mode, "ivLines", () => zeGetIvList(grp))
        }

        lines.push(
            ml("div", { class: "row mt-3" }, [
                ml("div", { class: "col" }, [
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col" }, ml("h2", {}, "{#ZE_CFG_TAB_IV_ID} " + ivLabel(el.id))),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4" }, "{#ZE_CFG_TAB_IV_ENABLED}"),
                        ml("div", { class: "col-2" }, attachFieldInfo(checkbox("invEn" + inv, "", el.enabled), "{#ZE_HELP_IV_ENABLED}")),
                        ml("div", { class: "col-6" }, ml("div", { style: "justify-content: space-between" }, [
                            ml("div", {}, null),
                            ml("div", { class: "flex", style: "float: right" }, [
                                CfgList.icon(iconExpand, "mr-2", "var(--fg)", mv("down")),
                                CfgList.icon(iconColapse, "mr-4", "var(--fg)", mv("up")),
                                CfgList.icon(iconDel, "", "red", () => { el.pos = -1; refresh() })
                            ])
                        ]))
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_NAME}"),
                        ml("div", { class: "col-8" }, attachFieldInfo(select("invId" + inv, el.id, ivOptions(el.id)), "{#ZE_HELP_IV_NAME}")),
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
    })

    const fragment = document.createDocumentFragment()
    fragment.append(...lines)
    return fragment
}
/*ENDIF_ENABLE_PLUGIN_ZEROEXPORT*/
