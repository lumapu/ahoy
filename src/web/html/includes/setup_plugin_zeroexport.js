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

const zePmTargets = [
    [0, "Sum"],
    [1, "L1"],
    [2, "L2"],
    [3, "L3"],
]

const zePmValues = [
    [1, "1"],
    [2, "2"],
    [3, "3"],
    [4, "4"],
    [5, "5"],
]

const zePmFunctions = [
    [0, "getPower"],
    [1, "getPowerMin"],
    [2, "getPowerMax"],
    [3, "getPowerAvg"],
]

const zePrioFunctions = [
    [0, "iv %"],
    [1, "iv order"],
    [2, "bat SoC"],
]

// TODO: fill with the enabled battery configs (settings.bat.cfgs) as soon as the battery selection is implemented
const zeBatIds = []

const zeFields = [
    ...CfgList.tab("{#ZE_CFG_TAB_GENERAL}", [
        { key: "enabled", id: "zeCfg_enabled", label: "{#ZE_CFG_TAB_GENERAL_ENABLE}", type: "checkbox", help: "{#ZE_HELP_ENABLE}", def: false },
        { key: "name", id: "zeCfg_name", label: "{#ZE_CFG_TAB_GENERAL_NAME}", type: "text", def: "" }
    ]),
    ...CfgList.tab("{#ZE_CFG_TAB_POWERMETER}", [
        { key: "pmId", id: "zeCfg_pmId", label: "{#ZE_CFG_TAB_POWERMETER_ID}", type: "select", help: "{#ZE_HELP_PM_ID}", options: (o) => pmOptions(o.pmId) },
        { key: "pmTarget", id: "zeCfg_pmTarget", label: "{#ZE_CFG_TAB_POWERMETER_TARGET}", type: "select", help: "{#ZE_HELP_PM_TARGET}", options: zePmTargets },
        { key: "pmValues", id: "zeCfg_pmValues", label: "{#ZE_CFG_TAB_POWERMETER_VALUES}", type: "select", help: "{#ZE_HELP_PM_VALUES}", options: zePmValues },
        { key: "pmFunction", id: "zeCfg_pmFunction", label: "{#ZE_CFG_TAB_POWERMETER_FUNCTION}", type: "select", help: "{#ZE_HELP_PM_FUNCTION}", options: zePmFunctions }
    ]),
    ...CfgList.tab("{#ZE_CFG_TAB_IV}", [
        {
            key: "inverters", type: "custom", def: () => [],
            // inverter lines, grp is the working copy of the group
            render: (grp) => [
                ml("div", { id: "ivLines" }, zeGetIvList(grp)),
                ml("div", { class: "row my-3" }, ml("div", { class: "col" }, ml("input", {
                    type: "button", value: decode("{#BTN_ADD}"), onclick: function () {
                        if (settings.dtu.iv.length > 0)
                            document.getElementById("ivLines").replaceChildren(zeGetIvList(grp, true))
                    }
                })))
            ],
            collect: (grp) => {
                const inverters = []

                // one DOM line per not deleted inverter, numbered 0..n-1 (see zeGetIvList)
                const lines = grp.inverters.filter((el) => el.pos >= 0).length
                for (let inv = 0; inv < lines; inv++) {
                    const invId = get("invId" + inv)
                    if (invId >= 0) {
                        inverters[inv] = {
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

                return { inverters: inverters }
            }
        }
    ]),
    ...CfgList.tab("{#ZE_CFG_TAB_BATTERY}", [
        { key: "batEnabled", id: "zeCfg_batEnabled", label: "{#ZE_CFG_TAB_BATTERY_ENABLED}", type: "checkbox", help: "{#ZE_HELP_BATTERY}" },
        { key: "batId", id: "zeCfg_batId", label: "{#ZE_CFG_TAB_BATTERY_ID}", type: "select", options: zeBatIds }
    ]),
    ...CfgList.tab("{#ZE_CFG_TAB_ADVANCED}", [
        { key: "setPoint", id: "setPoint", label: "{#ZE_CFG_TAB_ADVANCED_SETPOINT}", type: "number", help: "{#ZE_HELP_SETPOINT}", attrs: { min: "-32768", max: "32767", step: "1" } },
        { key: "minimum", id: "minimum", label: "{#ZE_CFG_TAB_ADVANCED_MINIMUM}", type: "checkbox", help: "{#ZE_HELP_MINIMUM}" },
        { key: "powerTolerance", id: "powerTolerance", label: "{#ZE_CFG_TAB_ADVANCED_POWERTOLERANCE}", type: "number", help: "{#ZE_HELP_TOLERANCE}", attrs: { min: "0", max: "255" } },
        { key: "powerMax", id: "powerMax", label: "{#ZE_CFG_TAB_ADVANCED_POWERMAX}", type: "number", help: "{#ZE_HELP_POWERMAX}", attrs: { min: "0", max: "65535" } },
        { key: "Kp", id: "Kp", label: "{#ZE_CFG_TAB_ADVANCED_KP}", type: "number", help: "{#ZE_HELP_KP}", attrs: { min: "0", max: "100", step: "1" } },
        { key: "Ki", id: "Ki", label: "{#ZE_CFG_TAB_ADVANCED_KI}", type: "number", help: "{#ZE_HELP_KI}", attrs: { min: "0", max: "100", step: "1" } },
        { key: "Kd", id: "Kd", label: "{#ZE_CFG_TAB_ADVANCED_KD}", type: "number", help: "{#ZE_HELP_KD}", attrs: { min: "0", max: "100", step: "1" } },
        { key: "prioFunction", id: "zeCfg_prioFunction", label: "{#ZE_CFG_TAB_ADVANCED_PRIORITY}", type: "select", help: "{#ZE_HELP_PRIORITY}", options: zePrioFunctions }
    ])
]

function zeModal(id) {
    zeList.edit(id, zeFields, {
        title: "{#BTN_EDIT}",
        newLabel: "{#BTN_SAVE}",
        // The dialog works on a deep copy, so adding, moving or deleting inverter lines does not touch
        // the live entry until the dialog is saved.
        copy: (found) => {
            const grp = JSON.parse(JSON.stringify(found))
            if (undefined === grp.inverters)
                grp.inverters = []
            return grp
        }
    })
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
                        ml("div", { class: "col" }, ml("h2", {}, "{#ZE_CFG_TAB_IV_NAME}: " + ivLabel(el.id))),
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
                        ml("div", { class: "col-8" }, select("invPmTarget" + inv, el.invPmTarget, zePmTargets)),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_NEWVALUES}"),
                        ml("div", { class: "col-8" }, ml("input", { id: "invPmNewValues" + inv, class: "text", type: "number", min: "1", max: "5", step: "1", value: el.invPmNewValues }, null)),
                    ]),
                    ml("div", { class: "row my-3" }, [
                        ml("div", { class: "col-4 a-c" }, "{#ZE_CFG_TAB_IV_PMFUNCTION}"),
                        ml("div", { class: "col-8" }, select("invPmGetPower" + inv, el.invPmGetPower, zePmFunctions)),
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
