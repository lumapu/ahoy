/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

/*IF_ENABLE_PLUGIN_CASHFLOW*/
const cfList = new CfgList({
    path: "cf",
    items: () => settings.cf.cfgs,
    nameLabel: "{#CF_CFG_NAME}",
    addLabel: "{#CF_BTN_CFG_ADD}",
    modal: (id) => cfModal(id)
})

function getCashflowCfgs() {
    return cfList.render()
}

function cfModal(id) {
    // TODO: not implemented yet, same pattern as batModal() / foModal():
    // define a field list (cfFields) and call cfList.edit(id, cfFields, { title: "..." })
}
/*ENDIF_ENABLE_PLUGIN_CASHFLOW*/
