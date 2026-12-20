
Shared helpers for the config lists of the setup page
(inverters, powermeter, consumer, zeroexport, battery, forecast, cashflow, ...).

Data model (mirrors the C++ side, see SettingXxx::toJson / fromJson):
   - identity: a unique key per entry, "id" (plugins) or "sn" (inverters)
   - pos:      sort key AND delete marker. -1 = delete, otherwise the rank of the entry
               among the active entries. The backend sorts by pos, so pos must always
               follow the order shown in the list (see renumber()).
   - modified: false = backend only updates pos, true = backend replaces the entry
Deleted entries stay in the array (pos = -1) until the config was saved, the backend
needs them to delete the entry.


 List view + bookkeeping for one array of configs.

   const batList = new CfgList({
       path: "bat",                         // DOM id of the list and key used in "changes"
       items: () => settings.bat.cfgs,      // lazy: settings is not loaded at include time
       nameLabel: "...",                    // header text of the name column (translation placeholder)
       addLabel: "...",                     // text of the add button (translation placeholder)
       modal: (key) => batModal(key),       // opens the edit dialog, key is undefined for a new entry
       key: "id"                            // optional, name of the identity property
   })

 Lists with a different layout derive from CfgList and override headerRow(), itemRow() and addRow().

 An edit dialog is described by a field list (see CfgList.tab() / edit()), one entry per field:
   key:     property of the config object, it is also the key sent to the backend
   id:      DOM id of the input
   label:   row label (translation placeholder)
   type:    "text" | "number" | "checkbox" | "select" | "password" | "custom"
   def:     default for a new entry, a value or a function returning the value
   attrs:   additional input attributes (min, max, step, ...), null removes a default attribute
   options: select options, an array or a function(obj) returning the array
   fmt:     function(value) applied to the value before it is shown
   parse:   function(value) applied to the value read back from the dialog
   help:    help text, wraps the input in attachFieldInfo()
   save:    false = the field is shown but not stored
   into:    the field is not stored by collect(), the plugin stores it itself
   custom:  render(obj) returns the row(s), optional collect(obj) returns an object that is merged into the entry
 Translation placeholders must stay complete string literals in the plugin files,
 the translation step does not see strings that are assembled at runtime.



 Standard edit dialog built from a field list with tabs.
   o.title:    dialog title, the name of the entry is appended (translation placeholder)
   o.newLabel: text of the save button for a new entry, default "add" (translation placeholder)
   o.copy:     optional function(entry) returning the object the dialog works on, so the live entry stays
               untouched until the dialog is saved