(() => {
    "use strict";

    const activityMeta = [
        ["breakfast", "早餐", "☀"],
        ["lunch", "午餐", "◐"],
        ["dinner", "晚餐", "●"],
        ["sleep", "睡眠", "☾"],
        ["work", "工作", "⚒"],
        ["guard", "守卫", "◆"]
    ];

    const state = {
        residents: [],
        bySlot: new Map(),
        rows: new Map(),
        session: undefined,
        selectedSlot: null,
        drafts: new Map(),
        search: "",
    };

    const elements = {
        count: document.getElementById("resident-count"),
        search: document.getElementById("resident-search"),
        list: document.getElementById("resident-list"),
        empty: document.getElementById("empty-residents"),
        noSelection: document.getElementById("no-selection"),
        editor: document.getElementById("schedule-editor"),
        selectedName: document.getElementById("selected-name"),
        selectedSlot: document.getElementById("selected-slot"),
        grid: document.getElementById("schedule-grid"),
        apply: document.getElementById("apply-button"),
        reset: document.getElementById("reset-button"),
        close: document.getElementById("close-button"),
        toast: document.getElementById("toast"),
    };

    const clone = value => JSON.parse(JSON.stringify(value));

    const activityLabels = {
        breakfast: "早餐",
        lunch: "午餐",
        dinner: "晚餐",
        sleep: "睡眠",
        work: "工作",
        guard: "守卫"
    };

    const nativeTextMap = new Map([
        ["Schedule saved", "日程已保存"],
        ["Default times restored", "已恢复默认时间"],
        ["The resident is currently unavailable", "该家庭成员当前不可用"],
        ["A schedule start and end hour cannot be identical", "日程的开始时间和结束时间不能相同"],
        ["Native schedule validation rejected the update", "原生日程校验拒绝了本次更新"],
        ["Native schedule reset failed", "原生日程重置失败"],
    ]);

    function activityLabel(key) {
        return activityLabels[key] || key;
    }

    function localizeNativeText(value) {
        const text = String(value || "");
        return nativeTextMap.get(text) || text;
    }

    function invokeNative(name, payload = "") {
        const fn = window[name];
        if (typeof fn !== "function") {
            console.warn(`Prisma listener ${name} is not registered yet.`);
            return false;
        }
        fn(typeof payload === "string" ? payload : JSON.stringify(payload));
        return true;
    }

    function currentResident() {
        return state.bySlot.get(state.selectedSlot) || null;
    }

    function makeDraft(resident) {
        return {
            schedules: clone(resident.schedules),
        };
    }

    function currentDraft() {
        const resident = currentResident();
        if (!resident) return null;
        if (!state.drafts.has(resident.slot)) {
            state.drafts.set(resident.slot, makeDraft(resident));
        }
        return state.drafts.get(resident.slot);
    }

    function draftMatchesResident(draft, resident) {
        if (!draft || !resident) return true;
        return JSON.stringify(draft.schedules) === JSON.stringify(resident.schedules);
    }

    function isDirty(slot) {
        const resident = state.bySlot.get(slot);
        const draft = state.drafts.get(slot);
        return Boolean(resident && draft && !draftMatchesResident(draft, resident));
    }

    function filteredResidents() {
        const query = state.search.trim().toLocaleLowerCase();
        if (!query) return state.residents;
        return state.residents.filter(resident =>
            (resident.name || "").toLocaleLowerCase().includes(query) ||
            String(resident.slot).includes(query)
        );
    }

    function updateRow(slot) {
        const row = state.rows.get(slot);
        if (!row) return;
        const selected = slot === state.selectedSlot;
        row.classList.toggle("selected", selected);
        row.setAttribute("aria-selected", String(selected));
        row.querySelector(".dirty-mark").classList.toggle("hidden", !isDirty(slot));
    }

    function refreshSelection(previousSlot) {
        if (previousSlot !== state.selectedSlot) updateRow(previousSlot);
        updateRow(state.selectedSlot);
        renderEditor();
    }

    function renderResidents() {
        state.rows.clear();
        const residents = filteredResidents();
        elements.list.innerHTML = "";
        elements.empty.classList.toggle("hidden", residents.length !== 0);

        for (const resident of residents) {
            const row = document.createElement("button");
            row.type = "button";
            row.className = "resident-row";
            row.setAttribute("role", "option");
            row.innerHTML = `
                <span class="resident-name"></span>
                <span class="resident-slot">#${resident.slot}</span>
                <i class="dirty-mark hidden"></i>
            `;
            row.querySelector(".resident-name").textContent =
                resident.name || `家庭成员 ${resident.slot}`;
            state.rows.set(resident.slot, row);
            updateRow(resident.slot);
            row.addEventListener("click", () => {
                const previousSlot = state.selectedSlot;
                state.selectedSlot = resident.slot;
                refreshSelection(previousSlot);
            });
            elements.list.appendChild(row);
        }
    }

    function hourOptions(selected, allowEndOfDay = false) {
        let html = "";
        const maximumHour = allowEndOfDay ? 24 : 23;
        for (let hour = 0; hour <= maximumHour; hour += 1) {
            const label = `${String(hour).padStart(2, "0")}:00`;
            html += `<option value="${hour}" ${
                hour === Number(selected) ? "selected" : ""
            }>${label}</option>`;
        }
        return html;
    }

    function timelineSegments(start, end) {
        const startPct = (start / 24) * 100;
        const endPct = (end / 24) * 100;
        if (start < end) {
            return `<span style="left:${startPct}%;width:${endPct - startPct}%"></span>`;
        }
        return `<span style="left:${startPct}%;right:0"></span>` +
            `<span class="second" style="left:0;width:${endPct}%"></span>`;
    }

    function renderScheduleCard(key, title, glyph, schedule) {
        const card = document.createElement("article");
        card.className = "schedule-card" + (schedule.configured ? "" : " not-configured");
        card.dataset.activity = key;
        const activeGuard = key === "guard";
        const stateLabel = schedule.enabled
            ? "已启用"
            : (schedule.configured ? "未启用" : "未设置地点");
        card.innerHTML = `
            <div class="schedule-card-header">
                <div class="activity-title">
                    <span class="activity-glyph">${glyph}</span>
                    <h3>${title}</h3>
                </div>
                <span class="config-chip ${schedule.enabled ? "on" : ""}">${stateLabel}</span>
            </div>
            ${activeGuard ? `
                <div class="guard-mode">
                    <div class="guard-mode-text">
                        <strong>${schedule.configured
                            ? (schedule.active ? "主动守卫" : "被动守卫")
                            : "尚未设置守卫地点"}</strong>
                        <small>${schedule.configured
                            ? "切换是否使用主动巡逻模式"
                            : "请先通过对话设置守卫地点"}</small>
                    </div>
                    <label class="switch">
                        <input class="guard-active" type="checkbox"
                            ${schedule.active ? "checked" : ""}
                            ${schedule.modeEditable ? "" : "disabled"}>
                        <span class="switch-track"></span>
                    </label>
                </div>
            ` : ""}
            <div class="time-controls">
                <div class="time-field">
                    <label>开始</label>
                    <select class="start-hour">${hourOptions(schedule.start)}</select>
                </div>
                <span class="time-arrow">→</span>
                <div class="time-field">
                    <label>结束</label>
                    <select class="end-hour">${hourOptions(schedule.end, true)}</select>
                </div>
            </div>
            <div class="timeline">${timelineSegments(
                Number(schedule.start),
                Number(schedule.end)
            )}</div>
        `;

        const startSelect = card.querySelector(".start-hour");
        const endSelect = card.querySelector(".end-hour");
        const update = () => {
            const draft = currentDraft();
            if (!draft) return;
            draft.schedules[key].start = Number(startSelect.value);
            draft.schedules[key].end = Number(endSelect.value);
            refreshSelection(state.selectedSlot);
        };
        startSelect.addEventListener("change", update);
        endSelect.addEventListener("change", update);

        const guardToggle = card.querySelector(".guard-active");
        if (guardToggle) {
            guardToggle.addEventListener("change", () => {
                const draft = currentDraft();
                if (!draft) return;
                draft.schedules.guard.active = guardToggle.checked;
                refreshSelection(state.selectedSlot);
            });
        }
        return card;
    }

    function renderEditor() {
        const resident = currentResident();
        const hasSelection = Boolean(resident);
        elements.noSelection.classList.toggle("hidden", hasSelection);
        elements.editor.classList.toggle("hidden", !hasSelection);
        if (!resident) return;

        const draft = currentDraft();
        elements.selectedName.textContent =
            resident.name || `家庭成员 ${resident.slot}`;
        elements.selectedSlot.textContent =
            `槽位 ${resident.slot} · ${resident.formId
                .toString(16)
                .toUpperCase()
                .padStart(8, "0")}`;
        elements.grid.innerHTML = "";
        for (const [key, title, glyph] of activityMeta) {
            elements.grid.appendChild(
                renderScheduleCard(key, title, glyph, draft.schedules[key])
            );
        }
        elements.apply.disabled = !isDirty(resident.slot);
    }

    function render() {
        elements.count.textContent = String(state.residents.length);
        renderResidents();
        renderEditor();
    }

    function showToast(message, error = false) {
        if (!message) return;
        elements.toast.textContent = message;
        elements.toast.classList.toggle("error", error);
        elements.toast.classList.add("visible");
        clearTimeout(showToast.timer);
        showToast.timer = setTimeout(
            () => elements.toast.classList.remove("visible"),
            3000
        );
    }

    function applyCurrent() {
        const resident = currentResident();
        const draft = currentDraft();
        if (!resident || !draft) return;

        for (const [key] of activityMeta) {
            if (Number(draft.schedules[key].start) ===
                Number(draft.schedules[key].end)) {
                showToast(
                    `${activityLabel(key)}的开始时间和结束时间不能相同。`,
                    true
                );
                return;
            }
        }

        invokeNative("mhiyhApplySchedules", {
            slot: resident.slot,
            formId: resident.formId,
            session: state.session,
            breakfast: {
                start: draft.schedules.breakfast.start,
                end: draft.schedules.breakfast.end
            },
            lunch: {
                start: draft.schedules.lunch.start,
                end: draft.schedules.lunch.end
            },
            dinner: {
                start: draft.schedules.dinner.start,
                end: draft.schedules.dinner.end
            },
            sleep: {
                start: draft.schedules.sleep.start,
                end: draft.schedules.sleep.end
            },
            work: {
                start: draft.schedules.work.start,
                end: draft.schedules.work.end
            },
            guard: {
                start: draft.schedules.guard.start,
                end: draft.schedules.guard.end,
                active: Boolean(draft.schedules.guard.active)
            }
        });
    }

    function resetCurrent() {
        const resident = currentResident();
        if (!resident) return;
        invokeNative("mhiyhResetSchedules", { slot: resident.slot, formId: resident.formId, session: state.session });
    }

    function mergeResidentState(newResidents, updatedSlot) {
        const oldResidents = state.bySlot;
        const bySlot = new Map();
        const oldDrafts = state.drafts;
        const nextDrafts = new Map();

        for (const resident of newResidents) {
            bySlot.set(resident.slot, resident);
            const oldResident = oldResidents.get(resident.slot);
            const oldDraft = oldDrafts.get(resident.slot);
            if (resident.slot !== updatedSlot && oldResident &&
                oldResident.formId === resident.formId && oldDraft &&
                !draftMatchesResident(oldDraft, oldResident)) {
                nextDrafts.set(resident.slot, oldDraft);
            }
        }

        state.bySlot = bySlot;
        state.residents = newResidents;
        state.drafts = nextDrafts;
    }

    window.mhiyhReceiveState = payload => {
        try {
            const data = typeof payload === "string" ? JSON.parse(payload) : payload;
            if (state.session !== data.session) {
                state.session = data.session;
                state.drafts.clear();
                state.selectedSlot = null;
                state.search = elements.search.value = "";
            }
            const previousSlot = state.selectedSlot;
            mergeResidentState(Array.isArray(data.residents) ? data.residents : [],
                data.success ? data.updatedSlot : undefined);
            state.selectedSlot = state.bySlot.has(previousSlot) ? previousSlot : (state.residents[0]?.slot ?? null);
            render();
            if (data.status) showToast(localizeNativeText(data.status), data.success === false);
        } catch (error) {
            console.error("Failed to receive MHiYH state", error);
            showToast("无法读取管理数据。", true);
        }
    };

    elements.search.addEventListener("input", event => {
        state.search = event.target.value;
        renderResidents();
    });
    elements.apply.addEventListener("click", applyCurrent);
    elements.reset.addEventListener("click", resetCurrent);
    elements.close.addEventListener("click", () => invokeNative("mhiyhClose"));
    document.addEventListener("keydown", event => {
        if (event.key === "Escape") invokeNative("mhiyhClose");
    });

    document.addEventListener("DOMContentLoaded", () => {
        render();
        invokeNative("mhiyhRequestState", "ready");
    });
})();
