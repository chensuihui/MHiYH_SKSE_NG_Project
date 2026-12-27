const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
const path = require("node:path");

for (const locale of ["en", "zh-CN"]) {
    const dir = path.join(__dirname, "..", "ui", locale, "PrismaUI/views/MHiYH");
    const html = fs.readFileSync(path.join(dir, "index.html"), "utf8");
    const source = fs.readFileSync(path.join(dir, "app.js"), "utf8");
    const element = () => ({
        dataset: {}, classList: { toggle() {}, add() {}, remove() {} },
        setAttribute() {}, addEventListener() {}, appendChild() {}, querySelector: element
    });
    let rows = 0;
    const document = {
        getElementById(id) {
            assert.ok(html.includes('id="' + id + '"'), id);
            return element();
        },
        createElement(tag) { if (tag === "button") rows++; return element(); }, addEventListener() {}
    };
    const window = {};
    const calls = [];
    for (const name of ["mhiyhApplySchedules", "mhiyhResetSchedules"]) {
        window[name] = payload => calls.push(JSON.parse(payload));
    }
    // Expose private functions in the test context only.
    vm.runInNewContext(source.replace("})();", "window.test = {currentDraft, isDirty, applyCurrent, resetCurrent, refreshSelection, state}; })();"),
        { window, document, console: { error(message, error) { throw error; } } });
    const api = window.test;
    const schedules = Object.fromEntries(["breakfast","lunch","dinner","sleep","work","guard"]
        .map(key => [key, {start: 8, end: 12, enabled: true, configured: true}]));
    const residents = [0,1].map(slot => ({slot, formId: 100 + slot, name: "Resident", schedules}));
    const update = (updatedSlot = -1, success = true) =>
        window.mhiyhReceiveState(JSON.stringify({residents, success, updatedSlot}));
    update();
    api.currentDraft().schedules.work.start = 9;
    api.applyCurrent();
    assert.equal(calls[0].formId, 100);
    assert.equal(calls[0].work.start, 9);
    update(0, false);
    assert.ok(api.isDirty(0));
    api.state.selectedSlot = 1;
    api.currentDraft().schedules.sleep.end = 13;
    api.resetCurrent();
    assert.equal(calls[1].formId, 101);
    update(1);
    assert.ok(api.isDirty(0));
    assert.ok(!api.isDirty(1));
    residents[0].formId = 200;
    update();
    assert.ok(!api.isDirty(0));
    const large = Array.from({ length: 1000 }, (_, slot) => ({slot, formId: slot + 1, schedules}));
    const load = session => window.mhiyhReceiveState(JSON.stringify({session, residents: large}));
    load(1);
    const before = rows;
    api.currentDraft().schedules.work.start = 11;
    api.refreshSelection(0);
    assert.equal(rows, before);
    assert.ok(api.isDirty(0));
    api.applyCurrent();
    assert.equal(calls.at(-1).session, 1);
    load(1);
    assert.ok(api.isDirty(0));
    load(2);
    assert.ok(!api.isDirty(0));
    assert.equal(api.state.bySlot.size, 1000);
    console.log(locale, "passed");
}
