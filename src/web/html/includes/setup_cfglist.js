/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/

// Shared helpers for the plugin config lists of the setup page
// (powermeter, consumer, battery, forecast, cashflow, ...).

function findPrevActive(arr, start) {
    for (let i = start - 1; i >= 0; i--) {
        if (arr[i].pos !== -1) return i;
    }
    return -1;
}

function findNextActive(arr, start) {
    for (let i = start + 1; i < arr.length; i++) {
        if (arr[i].pos !== -1) return i;
    }
    return -1;
}

function markChanged(path) {
    changes.push({ path: path })
    setHide("save", (changes.length == 0))
}

function move(arr, index, mode, path, cb) {
    if (mode === "del")
        arr[index].pos = -1;
    else {
        if (arr[index].pos === -1) return;

        const target = ("up" === mode) ? findPrevActive(arr, index) : findNextActive(arr, index);
        if (target === -1) return;

        [arr[index], arr[target]] = [arr[target], arr[index]];
        arr[index].pos = index
        arr[target].pos = target
    }

    markChanged(path)

    document.getElementById(path).replaceChildren(cb())
}

function getNextPos(cfg) {
    let nextPos = -1
    let found
    do {
        found = false
        nextPos++
        for (const c of cfg) {
            if (c.pos == nextPos) {
                found = true;
                break;
            }
        }
    } while (found);

    return nextPos
}

// List view + bookkeeping for one array of configs (settings.<path>.cfgs).
//
//   const batList = new CfgList({
//       path: "bat",                         // DOM id of the list and key used in "changes"
//       items: () => settings.bat.cfgs,      // lazy: settings is not loaded at include time
//       nameLabel: "...",                    // header text of the name column (translation placeholder)
//       addLabel: "...",                     // text of the add button (translation placeholder)
//       modal: (id) => batModal(id)          // opens the edit dialog, id is undefined for a new entry
//   })
//
// Translation placeholders must stay complete string literals in the plugin files,
// the translation step does not see strings that are assembled at runtime.
class CfgList {
    constructor(o) {
        this.path = o.path
        this.getItems = o.items
        this.nameLabel = o.nameLabel
        this.addLabel = o.addLabel
        this.modal = o.modal
    }

    list() {
        return this.getItems() || []
    }

    // --- list view -------------------------------------------------------

    static icon(paths, cls, fill, onclick) {
        const attr = { viewBox: "0 0 16 16" }
        if (cls)
            attr.class = cls
        attr.width = 20
        attr.height = 20
        attr.style = "fill: " + fill + "; cursor: pointer"
        attr.onclick = onclick
        return mlNs("svg", attr, getSvgPathes(paths))
    }

    // index = position in the underlying array (deleted entries included)
    actions(el, index) {
        const mv = (mode) => () => {
            move(this.list(), index, mode, this.path, () => this.fragment())
        }

        return ml("div", { class: "row", style: "justify-content: space-between" }, [
            ml("div", {}),
            ml("div", { class: "flex" }, [
                CfgList.icon(iconGear, "mr-4", "var(--fg)", () => { this.modal(el.id) }),
                CfgList.icon(iconExpand, "mr-2", "var(--fg)", mv("down")),
                CfgList.icon(iconColapse, "mr-4", "var(--fg)", mv("up")),
                CfgList.icon(iconDel, "", "red", mv("del"))
            ])
        ])
    }

    renderRows() {
        const items = this.list()
        const rows = []

        if (items.length) {
            rows.push(ml("div", { class: "row my-3" }, [
                ml("div", { class: "col-1" }),
                ml("div", { class: "col-4 bold" }, this.nameLabel),
                ml("div", { class: "col-7" })
            ]))
        }

        items.forEach((el, index) => {
            if (el.pos === -1) // deleted
                return
            if (undefined === el.modified)
                el.modified = false

            rows.push(ml("div", { class: "row my-1 py-2 line" }, [
                ml("div", { class: "col-1" }, badge(el.enabled)),
                ml("div", { class: "col-4" }, el.name),
                ml("div", { class: "col-7" }, this.actions(el, index))
            ]))
        })

        rows.push(ml("div", { class: "row my-4", style: "justify-content: space-between" }, [
            ml("div", {}),
            ml("div", {}, ml("input", { type: "button", value: decode(this.addLabel), onclick: () => { this.modal() } }))
        ]))

        return rows
    }

    fragment() {
        const f = document.createDocumentFragment()
        f.append(...this.renderRows())
        return f
    }

    // Container element, handed to grp() in setup.html
    render() {
        return ml("div", { id: this.path }, this.renderRows())
    }

    refresh() {
        document.getElementById(this.path).replaceChildren(this.fragment())
    }

    // --- bookkeeping -----------------------------------------------------

    find(id) {
        return this.list().find((e) => e.id == id)
    }

    indexOf(id) {
        return this.list().findIndex((e) => e.id == id)
    }

    nextId() {
        let nextId = 0
        for (const c of this.list()) {
            if (c.id >= nextId)
                nextId = c.id + 1
        }
        return nextId
    }

    nextPos() {
        return getNextPos(this.list())
    }

    // Object the edit dialog works on. A new entry is a copy of defaults with id and pos assigned.
    open(id, defaults) {
        if (undefined === id)
            return { isNew: true, obj: Object.assign({}, defaults, { id: this.nextId(), pos: this.nextPos() }) }
        return { isNew: false, obj: this.find(id) }
    }

    // Stores el (new entry: appended, existing entry: replaced), redraws, flags the change, closes the dialog.
    commit(el, isNew) {
        const items = this.getItems()
        const index = isNew ? -1 : this.indexOf(el.id)

        if (index < 0)
            items.push(el)
        else
            items.splice(index, 1, el)

        this.refresh()
        markChanged(this.path)
        modalClose()
    }

    // --- dialog frame ----------------------------------------------------

    // Bottom row (cancel + save). saveLabel is already decoded.
    static footer(onSave, saveLabel) {
        return ml("div", { class: "row mt-5", style: "justify-content: space-between" }, [
            ml("div", { id: "res" }, ""),
            ml("div", { class: "flex" }, [
                ml("input", { type: "button", value: "{#BTN_CANCEL}", class: "mr-2", onclick: () => { modalClose() } }),
                ml("input", { type: "button", value: saveLabel, onclick: onSave })
            ])
        ])
    }

    // sections: [[tabLabel, [rows...]], ...]. The first tab is visible, the others are hidden.
    // The tab label is only written once, the "div<label>" content id is derived from it.
    static tabbedBody(sections, footer) {
        return ml("div", {}, [
            tabs(sections.map((s) => s[0])),
            ...sections.map((s, i) => ml("div", { id: "div" + s[0], class: (0 === i) ? "tab-content" : "tab-content hide" }, s[1])),
            footer
        ])
    }
}
