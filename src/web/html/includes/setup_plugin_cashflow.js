/*IF_ENABLE_PLUGIN_CASHFLOW*/
function getCashflowCfgs() {
    let list = settings.cf.cfgs
    let html = []

    html.push(
        ml("div", { class: "row my-3" }, [
            ml("div", { class: "col bold" }, "{#CF_CFG_NAME}"),
            ml("div", { class: "col col-sm-0 bold" }, "{#CF_CFG_ENABLED}"),
            ml("div", { class: "col-1 col-sm-2 bold h-c" }),
            ml("div", { class: "col-1 col-sm-2 bold h-c" })
        ])
    )

    // TODO

    html.push(ml("div", { class: "row my-4", style: "justify-content: space-between" }, [
        ml("div", {}),
        ml("div", {}, ml("input", { type: "button", value: decode("{#CF_BTN_CFG_ADD}"), onclick: () => { cfModal() } }))
    ]))

    return ml("div", { id: "cf" }, html)
}

function cfModal(id) {

}
/*ENDIF_ENABLE_PLUGIN_CASHFLOW*/