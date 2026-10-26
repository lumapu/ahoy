/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

function getInverters() {
    let list = settings.dtu.iv
    let html = []

    if (list.length) {
        html.push(
            ml("div", { class: "row my-3" }, [
                ml("div", { class: "col-1 col-sm-0" }),
                ml("div", { class: "col-3 bold" }, "Name"),
                ml("div", { class: "col-4 bold" }, "Serial"),
                ml("div", { class: "col-4" })
            ])
        )

        for (iv of list) {
            if (iv.pos === -1) // deleted
                continue
            if (undefined === iv.modified)
                iv.modified = false;

            html.push(
                ml("div", { class: "row my-1 py-2 line" }, [
                    ml("div", { class: "col-1" }, badge(iv.en)),
                    ml("div", { class: "col-3" }, iv.name),
                    ml("div", { class: "col-4 num" }, iv.sn.toString(16).toUpperCase()),
                    ml("div", { class: "col-4 col-sm-4" }, ml("div", { class: "row", style: "justify-content: space-between" }, [
                        ml("div", {}),
                        ml("div", { class: "flex" }, [
                            mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-pos": iv.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { ivModal(this.dataset.pos) } }, getSvgPathes(iconGear)),
                            mlNs("svg", { viewBox: "0 0 16 16", class: "mr-2", width: 20, height: 20, "data-pos": iv.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.dtu.iv, parseInt(this.dataset.pos), "down", "dtu", getInverters) } }, getSvgPathes(iconExpand)),
                            mlNs("svg", { viewBox: "0 0 16 16", class: "mr-4", width: 20, height: 20, "data-pos": iv.pos, style: "fill: var(--fg); cursor: pointer", onclick: function () { move(settings.dtu.iv, parseInt(this.dataset.pos), "up", "dtu", getInverters) } }, getSvgPathes(iconColapse)),
                            mlNs("svg", { viewBox: "0 0 16 16", width: 20, height: 20, "data-pos": iv.pos, style: "fill: red; cursor: pointer", onclick: function () { move(settings.dtu.iv, parseInt(this.dataset.pos), "del", "dtu", getInverters) } }, getSvgPathes(iconDel)),
                        ])
                    ]))
                ])
            )
        }
    }

    html.push(ml("div", { class: "row my-4" }, ml("div", { class: "col" },
        ml("input", { type: "button", style: "float: right; margin-right: 0.5rem;", value: decode("{#BTN_INV_ADD}"), onclick: () => { ivModal() } })
    )))

    return ml("div", { id: "dtu" }, html)
}

function getIvByPos(pos) {
    for (iv of settings.dtu.iv) {
        if (iv.pos == pos)
            return iv
    }
    return undefined
}

function ivModal(pos) {
    let isNrf = true
    let channels = 1

    let obj = {}

    const newIv = (undefined === pos);

    if (newIv) {
        pos = getNextPos(settings.dtu.iv)
        obj = {
            pos: pos,
            sn: "",
            name: "",
            en: true,
            pwr: [400, 400, 400, 400, 400, 400],
            chName: [],
            yield: [],
            freq: 12,
            pa: 10
        }
    } else {
        obj = getIvByPos(pos)
        obj.sn = obj.sn.toString(16)
    }

    let lines = [];
    lines.push(ml("tr", {}, [
        ml("th", { style: "width: 10%;" }, "{#INV_INPUT}"),
        ml("th", {}, inverterInfoLabel("{#INV_MAX_MODULE_POWER} [Wp]", "{#INV_HELP_MODULE_POWER}")),
        ml("th", {}, "Name (optional)"),
        ml("th", {}, "{#INV_YIELD_CORR} [kWh] (optional)")
    ]));

    for (let i = 0; i < 6; i++) {
        lines.push(ml("tr", { id: "ch" + i }, [
            ml("td", {}, String(i + 1)),
            ml("td", {}, ml("input", { id: "ch_p" + i, class: "text", type: "number", max: 999, value: obj.pwr[i] }, null)),
            ml("td", {}, ml("input", { id: "ch_n" + i, class: "text", type: "text", maxlength: 15, value: (undefined === obj.chName[i]) ? "" : obj.chName[i] }, null)),
            ml("td", {}, ml("input", { id: "yld_c" + i, class: "text", type: "number", max: 999999, value: obj.yield[i], step: "0.001" }, null))
        ]));
    }

    /*IF_ESP32*/
    var nrfPa = [
        [0, "MIN ({#PIN_RECOMMENDED})"],
        [1, "LOW"],
        [2, "HIGH"],
        [3, "MAX ({#PIN_EXPERIMENTAL})"]
    ]
    var cmtPa = []
    var cmtFreq = []
    var freqFmt = new Intl.NumberFormat('en-US', {
        minimumIntegerDigits: 3,
        minimumFractionDigits: 2
    })

    for (var i = 0; i < 31; i++) {
        cmtPa.push([i, String(i - 10) + " dBm"]);
    }

    var cmtFreqRanges = [
        [860, 870], // Europe
        [905, 925], // USA / Indonesia
        [915, 928]  // Brazil
    ]
    var cmtFreqRange = cmtFreqRanges[Number(settings.sys.region)] || cmtFreqRanges[0]
    var cmtBaseFreq = cmtFreqRange[0]
    var cmtMaxFreq = cmtFreqRange[1]

    var i = 0
    while (cmtMaxFreq >= (cmtBaseFreq + i * 0.25)) {
        cmtFreq.push([i, freqFmt.format(cmtBaseFreq + i * 0.25) + " MHz"])
        i++
    }
    /*ENDIF_ESP32*/

    var ser = ml("input", { id: "sn", class: "text", type: "text", pattern: "(?:[0-9a-fA-F]{12}|A[0-9A-HJ-NPR-Y]{8})", maxlength: 12, value: obj.sn });

    let warn = []
    let warnings = []
    if (!settings.nrf.en)
        warn.push(ml("div", { class: "mr-2" }, badge(false, "{#NRF_NOT_AVAIL}", "warning")))
    /*IF_ESP32*/
    if (!settings.cmt.en)
        warn.push(badge(false, "{#CMT_NOT_AVAIL}", "warning"))
    /*ENDIF_ESP32*/
    if (warn.length) {
        warnings.push(
            ml("div", { class: "row my-2" }, warn)
        )
    }

    const cbClass = ["col-10 a-c", "col-2 col-md-5 my-3 a-c indicator"]
    var html = ml("div", {}, [
        tabs(["{#TAB_GENERAL}", "{#TAB_INPUTS}", "{#TAB_RADIO}", "{#TAB_ADVANCED}"]),
        ml("div", { id: "div{#TAB_GENERAL}", class: "tab-content" }, [
            divRow("{#INV_ENABLE}", checkbox("ivEn", "", obj.en)),
            divRow("{#INV_SERIAL}", attachFieldInfo(ser, "{#INV_HELP_SERIAL}")),
            divRow("Name", ml("input", { id: "ivName", class: "text", type: "text", value: obj.name })),
            ...warnings
        ]),
        ml("div", { id: "div{#TAB_INPUTS}", class: "tab-content hide" }, [
            ml("div", { class: "row mb-3" },
                ml("table", { class: "table" }, ml("tbody", {}, lines))
            )
        ]),
        ml("div", { id: "div{#TAB_RADIO}", class: "tab-content hide" }, [
            /*IF_ESP32*/
            ml("div", { id: "setcmt" }, [
                divRow("{#INV_FREQUENCY}", select("freq", obj.freq, cmtFreq)),
                divRow("{#INV_POWER_LEVEL}", attachFieldInfo(select("cmtPa", obj.pa, cmtPa), "{#INV_HELP_POWER_CMT}")),
                divRow("{#INV_SEARCH}", ml("input", { type: "button", value: "{#BTN_SEARCH}", class: "btn", onclick: function () { cmtSearch(); } }, null))
            ]),
            /*ENDIF_ESP32*/
            ml("div", { id: "setnrf" },
                divRow("{#INV_POWER_LEVEL}", attachFieldInfo(select("nrfPa", obj.pa, nrfPa), "{#INV_HELP_POWER_NRF}"))
            ),
        ]),
        ml("div", { id: "div{#TAB_ADVANCED}", class: "tab-content hide" }, [
            ml("div", { class: "row mb-3" }, [
                ml("div", { class: "col-10" }, "{#INV_PAUSE_DURING_NIGHT}"),
                ml("div", { class: "col-2" }, attachFieldInfo(checkbox("dis", "", obj.dis), "{#INV_HELP_NIGHT}"))
            ]),
            ml("div", { class: "row mb-3" }, [
                ml("div", { class: "col-10" }, "{#INV_ENCRYPTION}"),
                ml("div", { class: "col-2" }, attachFieldInfo(checkbox("enc", "", obj.enc), "{#INV_HELP_ENCRYPTION}"))
            ]),
            ml("div", { class: "row mb-3" }, [
                ml("div", { class: "col-10" }, "{#INV_RESTART_AT_MIDNIGHT}"),
                ml("div", { class: "col-2" }, attachFieldInfo(checkbox("restartAtMidnight", "", obj.restartAtMidnight), "{#INV_HELP_RESTART}"))
            ])
        ]),
        ml("div", { class: "row mt-5", style: "justify-content: space-between" }, [
            ml("div", { id: "res" }, ""),
            ml("div", { class: "flex" }, [
                ml("input", { type: "button", value: "{#BTN_CANCEL}", class: "mr-2", onclick: function () { modalClose() } }),
                ml("input", { id: "btnDone", type: "button", value: decode((undefined === pos) ? "{#BTN_DONE}" : "{#BTN_CLOSE}"), onclick: function () { save(pos, newIv) } })
            ])
        ])
    ]);

    ['keyup', 'change'].forEach(function (evt) {
        ser.addEventListener(evt, (e) => {
            var sn = parseInt(ser.value, 16)
            sn = Math.floor(sn / Math.pow(2, 32))

            channels = 1
            switch (sn & 0x00f0) {
                case 0x0010: channels = 1; break;
                case 0x0040: channels = 2; break;
                case 0x0060: channels = 4; break;
                case 0x0080: channels = 6; break;
            }
            if ((sn & 0xffff) == 0x1410)
                channels = 2;
            if (((sn & 0xffff) == 0x1420) || ((sn & 0xffff) == 0x1421))
                channels = 4;
            if ((sn & 0xffff) == 0x1520)
                channels = 4;
            for (var i = 0; i < 6; i++) {
                setHide("ch" + i, (i >= channels));
            }

            isNrf = true
            switch (sn & 0xff00) {
                case 0x1000: isNrf = true; break;
                case 0x1100:
                    switch (sn & 0x000f) {
                        case 0x0004:
                        case 0x0005:
                        case 0x0006: isNrf = false; break;
                        default: isNrf = true; break;
                    }
                    break;
                case 0x1300: isNrf = false; break;
                case 0x1400: isNrf = false; break;
                case 0x1500: isNrf = false; break;
            }
            setHide("setcmt", isNrf)
            setHide("setnrf", !isNrf)

        })
    });

    modal((undefined === pos) ? "{#INV_ADD_MODAL} " : "{#INV_EDIT_MODAL}: " + obj.name, html)
    ser.dispatchEvent(new Event('change'));

    function save(pos, newIv) {
        if (!ser.checkValidity()) {
            ser.reportValidity()
            return
        }

        let sn = get("sn")
        if (sn[0] == 'A')
            sn = convHerf(sn)
        sn = parseInt(sn, 16)

        iv = {
            pos: pos,
            modified: true,
            en: get("ivEn"),
            name: get("ivName"),
            modified: true,
            sn: sn,
            freq: get("freq"),
            pa: ((isNrf) ? get("nrfPa") : get("cmtPa")),
            dis: get("dis"),
            restartAtMidnight: get("restartAtMidnight"),
            enc: get("enc"),
            yield: [],
            pwr: [],
            chName: []
        }
        for (let i = 0; i < channels; i++) {
            iv.yield[i] = get("yld_c" + i)
            iv.pwr[i] = get("ch_p" + i)
            iv.chName[i] = get("ch_n" + i)
        }

        if (!newIv) {
            if (settings.dtu.iv[pos].sn == iv.sn.toString(16)) // edit
                settings.dtu.iv.splice(pos, 1, iv)
            else { // change sn
                settings.dtu.iv[pos].sn = parseInt(settings.dtu.iv[pos].sn, 16)
                settings.dtu.iv[pos].pos = -1
                settings.dtu.iv.push(iv)
            }
        } else
            settings.dtu.iv.push(iv)

        document.getElementById("dtu").replaceChildren(getInverters())
        changes.push({ path: "dtu" })
        setHide("save", (changes.length == 0))
        modalClose()
    }

    function convHerf(sn) {
        let sn_int = 0n;
        const CHARS = "0123456789ABCDEFGHJKLMNPRSTUVWXY";

        for (let i = 0; i < 9; ++i) {
            const pos = CHARS.indexOf(sn[i])
            const shift = 42 - 5 * i - (i <= 2 ? 0 : 2)
            sn_int |= BigInt(pos) << BigInt(shift)
        }

        let first4Hex = (sn_int >> 32n) & 0xFFFFn

        if (first4Hex === 0x2841n)
            first4Hex = 0x1121n
        else if (first4Hex === 0x2821n)
            first4Hex = 0x1141n
        else if (first4Hex === 0x2801n)
            first4Hex = 0x1161n

        sn_int = (sn_int & ~(0xFFFFn << 32n)) | (first4Hex << 32n);

        return sn_int.toString(16)
    }

    function cmtSearch() {
        var o = {}
        o.cmd = "cmt_search"
        o.token = "*"
        o.id = obj.pos

        getAjax("/api/ctrl", (ob) => {
            if (ob.success == true)
                modalStatus("{#SUCCESSFUL_EXECUTED}")
            else
                modalStatus("{#FAILED}: " + ob.error, "error")
        }, "POST", JSON.stringify(o));
    }
}