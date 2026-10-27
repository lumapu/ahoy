/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

// Inverter list: the identity of an inverter is its serial number (sn), pos is the sort key / delete marker.
class IvList extends CfgList {
    headerRow() {
        return ml("div", { class: "row my-3" }, [
            ml("div", { class: "col-1 col-sm-0" }),
            ml("div", { class: "col-3 bold" }, "Name"),
            ml("div", { class: "col-4 bold" }, "Serial"),
            ml("div", { class: "col-4" })
        ])
    }

    itemRow(iv, index) {
        return ml("div", { class: "row my-1 py-2 line" }, [
            ml("div", { class: "col-1" }, badge(iv.en)),
            ml("div", { class: "col-3" }, iv.name),
            ml("div", { class: "col-4 num" }, iv.sn.toString(16).toUpperCase()),
            ml("div", { class: "col-4 col-sm-4" }, this.actions(iv, index))
        ])
    }

    addRow() {
        return ml("div", { class: "row my-4" }, ml("div", { class: "col" },
            ml("input", { type: "button", style: "float: right; margin-right: 0.5rem;", value: decode("{#BTN_INV_ADD}"), onclick: () => { this.modal() } })
        ))
    }
}

const ivList = new IvList({
    path: "dtu",
    items: () => settings.dtu.iv,
    key: "sn",
    modal: (sn) => ivModal(sn)
})

function getInverters() {
    return ivList.render()
}

// Plugins reference an inverter by its serial number, so reordering or deleting inverters
// never changes which inverter a plugin uses.
function ivRef(iv) {
    return iv.sn
}

// Text for a stored inverter reference. A reference that points to no inverter
// (deleted, or a legacy index) is shown as "? <ref>" instead of silently selecting another inverter.
function ivLabel(ref) {
    const iv = settings.dtu.iv.find((e) => e.pos !== -1 && ivRef(e) == ref)
    if (undefined !== iv)
        return iv.name || iv.sn.toString(16).toUpperCase()
    return "? " + Number(ref).toString(16).toUpperCase()
}

// Options [[ref, label], ...] for a select. current = reference stored in the config (optional).
function ivOptions(current) {
    const opts = []
    for (const iv of settings.dtu.iv) {
        if (iv.pos !== -1) // not deleted
            opts.push([ivRef(iv), ivLabel(ivRef(iv))])
    }
    if (undefined !== current && "" !== current && !opts.some((o) => o[0] == current))
        opts.push([current, ivLabel(current)])
    return opts
}

function ivModal(sn) {
    let isNrf = true
    let channels = 1

    const { obj: found, isNew } = ivList.open(sn, {
        sn: "",
        name: "",
        en: true,
        pwr: [400, 400, 400, 400, 400, 400],
        chName: [],
        yield: [],
        freq: 12,
        pa: 10
    })

    // The dialog works on a copy (the serial is shown as hex string), the live entry is only
    // replaced when the dialog is saved.
    const obj = Object.assign({}, found)
    if (!isNew)
        obj.sn = found.sn.toString(16)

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

    var html = CfgList.tabbedBody([
        ["{#TAB_GENERAL}", [
            divRow("{#INV_ENABLE}", checkbox("ivEn", "", obj.en)),
            divRow("{#INV_SERIAL}", attachFieldInfo(ser, "{#INV_HELP_SERIAL}")),
            divRow("Name", ml("input", { id: "ivName", class: "text", type: "text", value: obj.name })),
            ...warnings
        ]],
        ["{#TAB_INPUTS}", [
            ml("div", { class: "row mb-3" },
                ml("table", { class: "table" }, ml("tbody", {}, lines))
            )
        ]],
        ["{#TAB_RADIO}", [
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
        ]],
        ["{#TAB_ADVANCED}", [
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
        ]]
    ], CfgList.footer(() => save(), decode(isNew ? "{#BTN_DONE}" : "{#BTN_CLOSE}"), "btnDone"));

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

    modal(isNew ? "{#INV_ADD_MODAL} " : "{#INV_EDIT_MODAL}: " + obj.name, html)
    ser.dispatchEvent(new Event('change'));

    function save() {
        if (!ser.checkValidity()) {
            ser.reportValidity()
            return
        }

        let sn = get("sn")
        if (sn[0] == 'A')
            sn = convHerf(sn)
        sn = parseInt(sn, 16)

        const iv = {
            pos: obj.pos,
            modified: true,
            en: get("ivEn"),
            name: get("ivName"),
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

        if (isNew)
            ivList.commit(iv, true)
        else if (found.sn == sn) // edit
            ivList.commit(iv, false)
        else { // change sn: the serial is the identity, so the old inverter is deleted and a new one is created
            found.pos = -1
            ivList.commit(iv, true)
        }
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
