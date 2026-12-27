Scriptname MHiYHMCM extends SKI_ConfigBase

; Resident picker and schedule editor v12:
; - no String[] display-name buffer
; - no dynamic resident OID map
; - ten fixed state options per page
; - names are read from ActorData.fullName through GetResidentNameBySlot()
; - diagnostic logging records both native-side return values (MHiYH.log)
;   and the values Papyrus receives (Papyrus.0.log)
; - selected resident row has no redundant "Resident" label
; - ordinary Enabled toggles remain read-only package-state previews
; - Guard keeps one read-only Enabled state plus one editable Active Guard mode toggle
; - Enabled means Passive Guard OR Active Guard
; - active and passive Guard share one marker/time window and are mutually exclusive
;
; This keeps the resident name, click target, and selected slot independent
; from temporary strings and option IDs created while OnPageReset is running.

Int Property ResidentsPerPage = 10 AutoReadOnly

String SearchText = ""
Int CurrentResidentPage = 0
Int TotalResidentMatches = 0
Int VisibleResidentCount = 0
String ResidentSummaryText = ""
String ResidentPageText = ""

Int SelectedSlot = -1
Actor SelectedActor = None
String SelectedName = "无"

Int ResidentSlot0 = -1
Int ResidentSlot1 = -1
Int ResidentSlot2 = -1
Int ResidentSlot3 = -1
Int ResidentSlot4 = -1
Int ResidentSlot5 = -1
Int ResidentSlot6 = -1
Int ResidentSlot7 = -1
Int ResidentSlot8 = -1
Int ResidentSlot9 = -1

String ResidentName0 = ""
String ResidentName1 = ""
String ResidentName2 = ""
String ResidentName3 = ""
String ResidentName4 = ""
String ResidentName5 = ""
String ResidentName6 = ""
String ResidentName7 = ""
String ResidentName8 = ""
String ResidentName9 = ""

Bool BreakfastEnabled = False
Int BreakfastStartHour = 7
Int BreakfastEndHour = 8
Bool LunchEnabled = False
Int LunchStartHour = 12
Int LunchEndHour = 13
Bool DinnerEnabled = False
Int DinnerStartHour = 18
Int DinnerEndHour = 19
Bool SleepEnabled = False
Int SleepStartHour = 22
Int SleepEndHour = 7
Bool WorkEnabled = False
Int WorkStartHour = 9
Int WorkEndHour = 17
Bool GuardEnabled = False
Bool ActiveGuardEnabled = False
Int GuardStartHour = 7
Int GuardEndHour = 22
Bool Dirty = False

Int SearchOID = -1
Int SelectedResidentOID = -1
Int BreakfastEnabledOID = -1
Int BreakfastStartOID = -1
Int BreakfastEndOID = -1
Int LunchEnabledOID = -1
Int LunchStartOID = -1
Int LunchEndOID = -1
Int DinnerEnabledOID = -1
Int DinnerStartOID = -1
Int DinnerEndOID = -1
Int SleepEnabledOID = -1
Int SleepStartOID = -1
Int SleepEndOID = -1
Int WorkEnabledOID = -1
Int WorkStartOID = -1
Int WorkEndOID = -1
Int GuardEnabledOID = -1
Int ActiveGuardEnabledOID = -1
Int GuardStartOID = -1
Int GuardEndOID = -1
Int ApplyOID = -1
Int RestoreOID = -1
Int CancelOID = -1

Function RebuildPageList()
    Pages = new String[1]
    Pages[0] = "居民日程"
EndFunction

Int Function GetVersion()
    Return 15
EndFunction

Event OnVersionUpdate(Int aVersion)
    If aVersion >= 15
        SearchText = ""
        CurrentResidentPage = 0
        TotalResidentMatches = 0
        VisibleResidentCount = 0
        SelectedSlot = -1
        SelectedActor = None
        SelectedName = "None"
        Dirty = False
        ClearVisibleResidents()
        RebuildPageList()
    EndIf
EndEvent

Event OnConfigInit()
    ModName = "我的家就是你的家 SKSE NG"
    RebuildPageList()
    ClearVisibleResidents()
EndEvent

Event OnConfigOpen()
    RebuildPageList()
EndEvent

Event OnConfigClose()
    Dirty = False
EndEvent

Function TraceNativeInt(String asCall, Int aiValue)
    Debug.Trace("[MHiYH MCM] Native " + asCall + " -> " + aiValue)
EndFunction

Function TraceNativeString(String asCall, String asValue)
    Debug.Trace("[MHiYH MCM] Native " + asCall + " -> '" + asValue + "'")
EndFunction

Function TraceNativeActor(String asCall, Actor akValue)
    Debug.Trace("[MHiYH MCM] Native " + asCall + " -> " + akValue)
EndFunction

Event OnPageReset(String aPage)
    RebuildResidentPage()

    Bool selectionChanged = EnsureValidSelection()
    If selectionChanged || !Dirty
        LoadSelectedSchedule()
    EndIf

    SetTitleText("居民日程")
    SetCursorFillMode(TOP_TO_BOTTOM)

    ; Left column.
    SetCursorPosition(0)
    AddHeaderOption("当前居民")
    SelectedResidentOID = AddTextOption("", SelectedName, OPTION_FLAG_DISABLED)

    Int editFlags = OPTION_FLAG_NONE
    If SelectedActor == None
        editFlags = OPTION_FLAG_DISABLED
    EndIf

    Int previewFlags = OPTION_FLAG_DISABLED

    AddHeaderOption("早餐")
    BreakfastEnabledOID = AddToggleOption("已启用", BreakfastEnabled, previewFlags)
    BreakfastStartOID = AddSliderOption("开始时间", BreakfastStartHour, "{0}", editFlags)
    BreakfastEndOID = AddSliderOption("结束时间", BreakfastEndHour, "{0}", editFlags)

    AddHeaderOption("午餐")
    LunchEnabledOID = AddToggleOption("已启用", LunchEnabled, previewFlags)
    LunchStartOID = AddSliderOption("开始时间", LunchStartHour, "{0}", editFlags)
    LunchEndOID = AddSliderOption("结束时间", LunchEndHour, "{0}", editFlags)

    AddHeaderOption("晚餐")
    DinnerEnabledOID = AddToggleOption("已启用", DinnerEnabled, previewFlags)
    DinnerStartOID = AddSliderOption("开始时间", DinnerStartHour, "{0}", editFlags)
    DinnerEndOID = AddSliderOption("结束时间", DinnerEndHour, "{0}", editFlags)

    AddHeaderOption("睡眠")
    SleepEnabledOID = AddToggleOption("已启用", SleepEnabled, previewFlags)
    SleepStartOID = AddSliderOption("开始时间", SleepStartHour, "{0}", editFlags)
    SleepEndOID = AddSliderOption("结束时间", SleepEndHour, "{0}", editFlags)

    AddHeaderOption("工作")
    WorkEnabledOID = AddToggleOption("已启用", WorkEnabled, previewFlags)
    WorkStartOID = AddSliderOption("开始时间", WorkStartHour, "{0}", editFlags)
    WorkEndOID = AddSliderOption("结束时间", WorkEndHour, "{0}", editFlags)

    AddHeaderOption("守卫")
    GuardEnabledOID = AddToggleOption("已启用", GuardEnabled, previewFlags)
    Int guardModeFlags = editFlags
    If SelectedActor != None && (!GuardEnabled || !MMTYHNative.HasMarker(SelectedActor, 3))
        guardModeFlags = OPTION_FLAG_DISABLED
    EndIf
    ActiveGuardEnabledOID = AddToggleOption("主动守卫", ActiveGuardEnabled, guardModeFlags)
    GuardStartOID = AddSliderOption("开始时间", GuardStartHour, "{0}", editFlags)
    GuardEndOID = AddSliderOption("结束时间", GuardEndHour, "{0}", editFlags)

    AddHeaderOption("更改")
    If Dirty
        AddTextOption("状态", "有未应用的更改", OPTION_FLAG_DISABLED)
    Else
        AddTextOption("状态", "无未应用的更改", OPTION_FLAG_DISABLED)
    EndIf
    ApplyOID = AddTextOption("应用", "保存", editFlags)
    RestoreOID = AddTextOption("恢复默认时间", "重置", editFlags)
    CancelOID = AddTextOption("取消", "放弃并关闭", OPTION_FLAG_NONE)

    ; Right column. Resident entries are fixed state options, so SkyUI sends
    ; OnSelectST directly to the matching row state. No OID lookup is involved.
    SetCursorPosition(1)
    AddHeaderOption("居民列表")
    SearchOID = AddInputOption("搜索", SearchText, OPTION_FLAG_NONE)
    AddTextOption("数据库", ResidentSummaryText, OPTION_FLAG_DISABLED)

    If TotalResidentMatches <= 0
        AddTextOption("没有匹配的居民", "", OPTION_FLAG_DISABLED)
    Else
        If TotalResidentMatches > ResidentsPerPage
            AddTextOption("页码", ResidentPageText, OPTION_FLAG_DISABLED)
        EndIf
        DrawResidentRows()
        DrawResidentNavigation()
    EndIf
EndEvent

Function ClearVisibleResidents()
    VisibleResidentCount = 0

    ResidentSlot0 = -1
    ResidentSlot1 = -1
    ResidentSlot2 = -1
    ResidentSlot3 = -1
    ResidentSlot4 = -1
    ResidentSlot5 = -1
    ResidentSlot6 = -1
    ResidentSlot7 = -1
    ResidentSlot8 = -1
    ResidentSlot9 = -1

    ResidentName0 = ""
    ResidentName1 = ""
    ResidentName2 = ""
    ResidentName3 = ""
    ResidentName4 = ""
    ResidentName5 = ""
    ResidentName6 = ""
    ResidentName7 = ""
    ResidentName8 = ""
    ResidentName9 = ""
EndFunction

Function SetVisibleResident(Int aiIndex, Int aiSlot, String asName)
    If asName == ""
        asName = "居民不可用 [槽位 " + aiSlot + "]"
    EndIf

    If aiIndex == 0
        ResidentSlot0 = aiSlot
        ResidentName0 = asName
    ElseIf aiIndex == 1
        ResidentSlot1 = aiSlot
        ResidentName1 = asName
    ElseIf aiIndex == 2
        ResidentSlot2 = aiSlot
        ResidentName2 = asName
    ElseIf aiIndex == 3
        ResidentSlot3 = aiSlot
        ResidentName3 = asName
    ElseIf aiIndex == 4
        ResidentSlot4 = aiSlot
        ResidentName4 = asName
    ElseIf aiIndex == 5
        ResidentSlot5 = aiSlot
        ResidentName5 = asName
    ElseIf aiIndex == 6
        ResidentSlot6 = aiSlot
        ResidentName6 = asName
    ElseIf aiIndex == 7
        ResidentSlot7 = aiSlot
        ResidentName7 = asName
    ElseIf aiIndex == 8
        ResidentSlot8 = aiSlot
        ResidentName8 = asName
    ElseIf aiIndex == 9
        ResidentSlot9 = aiSlot
        ResidentName9 = asName
    EndIf
EndFunction

Int Function GetVisibleResidentSlot(Int aiIndex)
    If aiIndex == 0
        Return ResidentSlot0
    ElseIf aiIndex == 1
        Return ResidentSlot1
    ElseIf aiIndex == 2
        Return ResidentSlot2
    ElseIf aiIndex == 3
        Return ResidentSlot3
    ElseIf aiIndex == 4
        Return ResidentSlot4
    ElseIf aiIndex == 5
        Return ResidentSlot5
    ElseIf aiIndex == 6
        Return ResidentSlot6
    ElseIf aiIndex == 7
        Return ResidentSlot7
    ElseIf aiIndex == 8
        Return ResidentSlot8
    ElseIf aiIndex == 9
        Return ResidentSlot9
    EndIf
    Return -1
EndFunction

String Function GetVisibleResidentName(Int aiIndex)
    If aiIndex == 0
        Return ResidentName0
    ElseIf aiIndex == 1
        Return ResidentName1
    ElseIf aiIndex == 2
        Return ResidentName2
    ElseIf aiIndex == 3
        Return ResidentName3
    ElseIf aiIndex == 4
        Return ResidentName4
    ElseIf aiIndex == 5
        Return ResidentName5
    ElseIf aiIndex == 6
        Return ResidentName6
    ElseIf aiIndex == 7
        Return ResidentName7
    ElseIf aiIndex == 8
        Return ResidentName8
    ElseIf aiIndex == 9
        Return ResidentName9
    EndIf
    Return ""
EndFunction

Function RebuildResidentPage()
    ClearVisibleResidents()

    Int registeredCount = MMTYHNative.GetRegisteredCount()
    TraceNativeInt("GetRegisteredCount()", registeredCount)

    Int pageStart = CurrentResidentPage * ResidentsPerPage
    Int matchIndex = 0
    Int slot = MMTYHNative.GetNextRegisteredSlot(-1, SearchText)
    TraceNativeInt("GetNextRegisteredSlot(after=-1, filter='" + SearchText + "')", slot)

    While slot >= 0
        If matchIndex >= pageStart && VisibleResidentCount < ResidentsPerPage
            String nativeName = MMTYHNative.GetResidentNameBySlot(slot)
            TraceNativeString("GetResidentNameBySlot(slot=" + slot + ")", nativeName)
            SetVisibleResident(VisibleResidentCount, slot, nativeName)
            Debug.Trace("[MHiYH MCM] Buffered resident index=" + VisibleResidentCount + " slot=" + slot + " name='" + nativeName + "'")
            VisibleResidentCount += 1
        EndIf

        matchIndex += 1
        Int previousSlot = slot
        slot = MMTYHNative.GetNextRegisteredSlot(previousSlot, SearchText)
        TraceNativeInt("GetNextRegisteredSlot(after=" + previousSlot + ", filter='" + SearchText + "')", slot)
    EndWhile

    TotalResidentMatches = matchIndex

    ; If filtering or unregistering made the current page empty, move to the
    ; last valid page and enumerate once more.
    If TotalResidentMatches > 0 && VisibleResidentCount <= 0 && CurrentResidentPage > 0
        CurrentResidentPage = (TotalResidentMatches - 1) / ResidentsPerPage
        RebuildResidentPage()
        Return
    EndIf

    ResidentSummaryText = registeredCount + " 名已登记；" + TotalResidentMatches + " 名匹配"

    Int totalPages = 1
    If TotalResidentMatches > 0
        totalPages = ((TotalResidentMatches - 1) / ResidentsPerPage) + 1
    EndIf
    ResidentPageText = (CurrentResidentPage + 1) + " / " + totalPages
EndFunction

Actor Function ResolveResidentActor(Int aiSlot)
    If aiSlot < 0 || aiSlot >= 1000
        Return None
    EndIf

    Actor resident = MMTYHNative.GetActorBySlot(aiSlot)
    TraceNativeActor("GetActorBySlot(slot=" + aiSlot + ")", resident)
    If resident != None
        Return resident
    EndIf

    Quest homeQuest = MHiYHController.GetHomeQuest()
    ReferenceAlias residentAlias = MHiYHController.GetResidentAlias(homeQuest, aiSlot)
    If residentAlias != None
        Return residentAlias.GetActorReference()
    EndIf

    Return None
EndFunction

Bool Function EnsureValidSelection()
    Int previousSlot = SelectedSlot

    If SelectedSlot >= 0
        SelectedActor = ResolveResidentActor(SelectedSlot)
        If SelectedActor == None || !MMTYHNative.IsRegistered(SelectedActor)
            SelectedSlot = -1
            SelectedActor = None
        EndIf
    EndIf

    If SelectedSlot < 0 && VisibleResidentCount > 0
        SelectedSlot = ResidentSlot0
        SelectedActor = ResolveResidentActor(SelectedSlot)
        SelectedName = ResidentName0
    ElseIf SelectedSlot >= 0
        SelectedName = MMTYHNative.GetResidentNameBySlot(SelectedSlot)
        TraceNativeString("GetResidentNameBySlot(selectedSlot=" + SelectedSlot + ")", SelectedName)
        If SelectedName == ""
            SelectedName = "居民槽位 " + SelectedSlot
        EndIf
    Else
        SelectedName = "没有匹配的居民"
    EndIf

    Return previousSlot != SelectedSlot
EndFunction

Function SelectVisibleResident(Int aiIndex)
    Int targetSlot = GetVisibleResidentSlot(aiIndex)
    Debug.Trace("[MHiYH MCM] SelectVisibleResident entered index=" + aiIndex + " targetSlot=" + targetSlot + " currentSlot=" + SelectedSlot)
    If targetSlot < 0
        Debug.Trace("[MHiYH MCM] SelectVisibleResident rejected invalid target slot")
        Return
    EndIf

    If targetSlot == SelectedSlot
        Return
    EndIf

    If !ConfirmDiscardChanges()
        Return
    EndIf

    SelectedSlot = targetSlot
    SelectedActor = ResolveResidentActor(SelectedSlot)
    SelectedName = GetVisibleResidentName(aiIndex)
    Debug.Trace("[MHiYH MCM] Selected buffered value slot=" + SelectedSlot + " actor=" + SelectedActor + " name='" + SelectedName + "'")
    If SelectedName == ""
        SelectedName = MMTYHNative.GetResidentNameBySlot(SelectedSlot)
        TraceNativeString("GetResidentNameBySlot(selectedSlot=" + SelectedSlot + ", fallback)", SelectedName)
    EndIf

    LoadSelectedSchedule()

    If SelectedActor == None
        ShowMessage("当前选择的居民暂时不可用。请加载该居民所在区域后重新打开 MCM。", False)
    EndIf

    ForcePageReset()
EndFunction

Function DrawResidentRows()
    If ResidentSlot0 >= 0
        If ResidentSlot0 == SelectedSlot
            AddTextOptionST("ResidentRow0", ResidentName0, "已选择", OPTION_FLAG_NONE)
        Else
            AddTextOptionST("ResidentRow0", ResidentName0, "选择", OPTION_FLAG_NONE)
        EndIf
    EndIf

    If ResidentSlot1 >= 0
        If ResidentSlot1 == SelectedSlot
            AddTextOptionST("ResidentRow1", ResidentName1, "已选择", OPTION_FLAG_NONE)
        Else
            AddTextOptionST("ResidentRow1", ResidentName1, "选择", OPTION_FLAG_NONE)
        EndIf
    EndIf

    If ResidentSlot2 >= 0
        If ResidentSlot2 == SelectedSlot
            AddTextOptionST("ResidentRow2", ResidentName2, "已选择", OPTION_FLAG_NONE)
        Else
            AddTextOptionST("ResidentRow2", ResidentName2, "选择", OPTION_FLAG_NONE)
        EndIf
    EndIf

    If ResidentSlot3 >= 0
        If ResidentSlot3 == SelectedSlot
            AddTextOptionST("ResidentRow3", ResidentName3, "已选择", OPTION_FLAG_NONE)
        Else
            AddTextOptionST("ResidentRow3", ResidentName3, "选择", OPTION_FLAG_NONE)
        EndIf
    EndIf

    If ResidentSlot4 >= 0
        If ResidentSlot4 == SelectedSlot
            AddTextOptionST("ResidentRow4", ResidentName4, "已选择", OPTION_FLAG_NONE)
        Else
            AddTextOptionST("ResidentRow4", ResidentName4, "选择", OPTION_FLAG_NONE)
        EndIf
    EndIf

    If ResidentSlot5 >= 0
        If ResidentSlot5 == SelectedSlot
            AddTextOptionST("ResidentRow5", ResidentName5, "已选择", OPTION_FLAG_NONE)
        Else
            AddTextOptionST("ResidentRow5", ResidentName5, "选择", OPTION_FLAG_NONE)
        EndIf
    EndIf

    If ResidentSlot6 >= 0
        If ResidentSlot6 == SelectedSlot
            AddTextOptionST("ResidentRow6", ResidentName6, "已选择", OPTION_FLAG_NONE)
        Else
            AddTextOptionST("ResidentRow6", ResidentName6, "选择", OPTION_FLAG_NONE)
        EndIf
    EndIf

    If ResidentSlot7 >= 0
        If ResidentSlot7 == SelectedSlot
            AddTextOptionST("ResidentRow7", ResidentName7, "已选择", OPTION_FLAG_NONE)
        Else
            AddTextOptionST("ResidentRow7", ResidentName7, "选择", OPTION_FLAG_NONE)
        EndIf
    EndIf

    If ResidentSlot8 >= 0
        If ResidentSlot8 == SelectedSlot
            AddTextOptionST("ResidentRow8", ResidentName8, "已选择", OPTION_FLAG_NONE)
        Else
            AddTextOptionST("ResidentRow8", ResidentName8, "选择", OPTION_FLAG_NONE)
        EndIf
    EndIf

    If ResidentSlot9 >= 0
        If ResidentSlot9 == SelectedSlot
            AddTextOptionST("ResidentRow9", ResidentName9, "已选择", OPTION_FLAG_NONE)
        Else
            AddTextOptionST("ResidentRow9", ResidentName9, "选择", OPTION_FLAG_NONE)
        EndIf
    EndIf
EndFunction

Function DrawResidentNavigation()
    If CurrentResidentPage > 0
        AddTextOptionST("ResidentPreviousPage", "上一页", "打开", OPTION_FLAG_NONE)
    EndIf

    If ((CurrentResidentPage + 1) * ResidentsPerPage) < TotalResidentMatches
        AddTextOptionST("ResidentNextPage", "下一页", "打开", OPTION_FLAG_NONE)
    EndIf
EndFunction

Function LoadSelectedSchedule()
    If SelectedActor == None || !MMTYHNative.IsRegistered(SelectedActor)
        BreakfastEnabled = False
        BreakfastStartHour = 7
        BreakfastEndHour = 8
        LunchEnabled = False
        LunchStartHour = 12
        LunchEndHour = 13
        DinnerEnabled = False
        DinnerStartHour = 18
        DinnerEndHour = 19
        SleepEnabled = False
        SleepStartHour = 22
        SleepEndHour = 7
        WorkEnabled = False
        WorkStartHour = 9
        WorkEndHour = 17
        GuardEnabled = False
        ActiveGuardEnabled = False
        GuardStartHour = 7
        GuardEndHour = 22
        Dirty = False
        Return
    EndIf

    BreakfastEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 4)
    BreakfastStartHour = MMTYHNative.GetScheduleStart(SelectedActor, 4)
    BreakfastEndHour = MMTYHNative.GetScheduleEnd(SelectedActor, 4)

    LunchEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 5)
    LunchStartHour = MMTYHNative.GetScheduleStart(SelectedActor, 5)
    LunchEndHour = MMTYHNative.GetScheduleEnd(SelectedActor, 5)

    DinnerEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 6)
    DinnerStartHour = MMTYHNative.GetScheduleStart(SelectedActor, 6)
    DinnerEndHour = MMTYHNative.GetScheduleEnd(SelectedActor, 6)

    SleepEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 1)
    SleepStartHour = MMTYHNative.GetScheduleStart(SelectedActor, 1)
    SleepEndHour = MMTYHNative.GetScheduleEnd(SelectedActor, 1)

    WorkEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 2)
    WorkStartHour = MMTYHNative.GetScheduleStart(SelectedActor, 2)
    WorkEndHour = MMTYHNative.GetScheduleEnd(SelectedActor, 2)

    Bool passiveGuardEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 7)
    ActiveGuardEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 3)
    GuardEnabled = passiveGuardEnabled || ActiveGuardEnabled
    ; Both modes are always saved with the same time window.
    GuardStartHour = MMTYHNative.GetScheduleStart(SelectedActor, 7)
    GuardEndHour = MMTYHNative.GetScheduleEnd(SelectedActor, 7)

    Dirty = False
EndFunction

Bool Function ConfirmDiscardChanges()
    If !Dirty
        Return True
    EndIf

    Return ShowMessage("是否放弃 " + SelectedName + " 的未应用更改？", True, "放弃", "继续编辑")
EndFunction

Event OnOptionInputOpen(Int aOption)
    If aOption == SearchOID
        SetInputDialogStartText(SearchText)
    EndIf
EndEvent

Event OnOptionInputAccept(Int aOption, String aValue)
    If aOption != SearchOID
        Return
    EndIf

    If !ConfirmDiscardChanges()
        SetInputOptionValue(SearchOID, SearchText)
        Return
    EndIf

    Dirty = False
    SearchText = aValue
    CurrentResidentPage = 0
    SelectedSlot = -1
    SelectedActor = None
    RebuildResidentPage()
    EnsureValidSelection()
    LoadSelectedSchedule()
    SetInputOptionValue(SearchOID, SearchText, True)
    ForcePageReset()
EndEvent

Event OnOptionSelect(Int aOption)
    If aOption == ActiveGuardEnabledOID
        ActiveGuardEnabled = !ActiveGuardEnabled
        SetToggleOptionValue(ActiveGuardEnabledOID, ActiveGuardEnabled)
        Dirty = True
    ElseIf aOption == ApplyOID
        ApplyBufferedSchedules()
    ElseIf aOption == RestoreOID
        RestoreDefaultTimes()
    ElseIf aOption == CancelOID
        CancelAndClose()
    EndIf
EndEvent

Event OnOptionSliderOpen(Int aOption)
    If aOption == BreakfastStartOID
        ConfigureStartSlider(BreakfastStartHour, 7)
    ElseIf aOption == BreakfastEndOID
        ConfigureEndSlider(BreakfastEndHour, 8)
    ElseIf aOption == LunchStartOID
        ConfigureStartSlider(LunchStartHour, 12)
    ElseIf aOption == LunchEndOID
        ConfigureEndSlider(LunchEndHour, 13)
    ElseIf aOption == DinnerStartOID
        ConfigureStartSlider(DinnerStartHour, 18)
    ElseIf aOption == DinnerEndOID
        ConfigureEndSlider(DinnerEndHour, 19)
    ElseIf aOption == SleepStartOID
        ConfigureStartSlider(SleepStartHour, 22)
    ElseIf aOption == SleepEndOID
        ConfigureEndSlider(SleepEndHour, 7)
    ElseIf aOption == WorkStartOID
        ConfigureStartSlider(WorkStartHour, 9)
    ElseIf aOption == WorkEndOID
        ConfigureEndSlider(WorkEndHour, 17)
    ElseIf aOption == GuardStartOID
        ConfigureStartSlider(GuardStartHour, 7)
    ElseIf aOption == GuardEndOID
        ConfigureEndSlider(GuardEndHour, 22)
    EndIf
EndEvent

Function ConfigureStartSlider(Int aiCurrent, Int aiDefault)
    SetSliderDialogStartValue(aiCurrent)
    SetSliderDialogDefaultValue(aiDefault)
    SetSliderDialogRange(0.0, 23.0)
    SetSliderDialogInterval(1.0)
EndFunction

Function ConfigureEndSlider(Int aiCurrent, Int aiDefault)
    SetSliderDialogStartValue(aiCurrent)
    SetSliderDialogDefaultValue(aiDefault)
    SetSliderDialogRange(0.0, 24.0)
    SetSliderDialogInterval(1.0)
EndFunction

Event OnOptionSliderAccept(Int aOption, Float aValue)
    Int hourValue = aValue as Int

    If aOption == BreakfastStartOID
        BreakfastStartHour = hourValue
        SetSliderOptionValue(BreakfastStartOID, hourValue, "{0}")
    ElseIf aOption == BreakfastEndOID
        BreakfastEndHour = hourValue
        SetSliderOptionValue(BreakfastEndOID, hourValue, "{0}")
    ElseIf aOption == LunchStartOID
        LunchStartHour = hourValue
        SetSliderOptionValue(LunchStartOID, hourValue, "{0}")
    ElseIf aOption == LunchEndOID
        LunchEndHour = hourValue
        SetSliderOptionValue(LunchEndOID, hourValue, "{0}")
    ElseIf aOption == DinnerStartOID
        DinnerStartHour = hourValue
        SetSliderOptionValue(DinnerStartOID, hourValue, "{0}")
    ElseIf aOption == DinnerEndOID
        DinnerEndHour = hourValue
        SetSliderOptionValue(DinnerEndOID, hourValue, "{0}")
    ElseIf aOption == SleepStartOID
        SleepStartHour = hourValue
        SetSliderOptionValue(SleepStartOID, hourValue, "{0}")
    ElseIf aOption == SleepEndOID
        SleepEndHour = hourValue
        SetSliderOptionValue(SleepEndOID, hourValue, "{0}")
    ElseIf aOption == WorkStartOID
        WorkStartHour = hourValue
        SetSliderOptionValue(WorkStartOID, hourValue, "{0}")
    ElseIf aOption == WorkEndOID
        WorkEndHour = hourValue
        SetSliderOptionValue(WorkEndOID, hourValue, "{0}")
    ElseIf aOption == GuardStartOID
        GuardStartHour = hourValue
        SetSliderOptionValue(GuardStartOID, hourValue, "{0}")
    ElseIf aOption == GuardEndOID
        GuardEndHour = hourValue
        SetSliderOptionValue(GuardEndOID, hourValue, "{0}")
    Else
        Return
    EndIf

    Dirty = True
EndEvent

Function ApplyBufferedSchedules()
    If SelectedActor == None
        Return
    EndIf

    If BreakfastStartHour == BreakfastEndHour || LunchStartHour == LunchEndHour || DinnerStartHour == DinnerEndHour || SleepStartHour == SleepEndHour || WorkStartHour == WorkEndHour || GuardStartHour == GuardEndHour
        ShowMessage("开始时间和结束时间不能相同。", False)
        Return
    EndIf

    ; Dialogue owns ordinary package activation and whether a Guard location
    ; exists. MCM edits only the Guard mode. Guard Enabled is Passive OR Active.
    ; Therefore saving Active ON selects Active, while saving Active OFF selects
    ; Passive. MCM never turns a configured Guard location off.
    BreakfastEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 4)
    LunchEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 5)
    DinnerEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 6)
    SleepEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 1)
    WorkEnabled = MMTYHNative.IsScheduleEnabled(SelectedActor, 2)
    Bool persistedPassiveGuard = MMTYHNative.IsScheduleEnabled(SelectedActor, 7)
    Bool persistedActiveGuard = MMTYHNative.IsScheduleEnabled(SelectedActor, 3)
    ; Include the buffered Active value so an inconsistent old state can still
    ; be repaired by explicitly selecting Active Guard.
    GuardEnabled = persistedPassiveGuard || persistedActiveGuard || ActiveGuardEnabled

    Bool applied = MMTYHNative.SetActivitySchedules(SelectedActor, BreakfastEnabled, BreakfastStartHour, BreakfastEndHour, LunchEnabled, LunchStartHour, LunchEndHour, DinnerEnabled, DinnerStartHour, DinnerEndHour, SleepEnabled, SleepStartHour, SleepEndHour, WorkEnabled, WorkStartHour, WorkEndHour, GuardEnabled, ActiveGuardEnabled, GuardStartHour, GuardEndHour)

    If !applied
        ShowMessage("无法应用日程，所有数值均未更改。", False)
        Return
    EndIf

    MHiYHController.RequestScheduleRefresh(False)
    LoadSelectedSchedule()
    ShowMessage("日程已应用于 " + SelectedName + "。", False)
    ForcePageReset()
EndFunction

Function RestoreDefaultTimes()
    If SelectedActor == None
        Return
    EndIf

    If !ShowMessage("是否为 " + SelectedName + " 恢复早餐、午餐、晚餐、睡眠、工作和守卫的默认时间？各 Package 的启用状态不会改变。", True, "恢复", "取消")
        Return
    EndIf

    BreakfastStartHour = 7
    BreakfastEndHour = 8
    LunchStartHour = 12
    LunchEndHour = 13
    DinnerStartHour = 18
    DinnerEndHour = 19
    SleepStartHour = 22
    SleepEndHour = 7
    WorkStartHour = 9
    WorkEndHour = 17
    GuardStartHour = 7
    GuardEndHour = 22
    Dirty = True
    ForcePageReset()
EndFunction

Function CancelAndClose()
    LoadSelectedSchedule()
    UI.Invoke("Journal Menu", "_root.QuestJournalFader.Menu_mc.ConfigPanelClose")
    UI.Invoke("Journal Menu", "_root.QuestJournalFader.Menu_mc.CloseMenu")
EndFunction

Event OnOptionHighlight(Int aOption)
    If aOption == SearchOID
        SetInfoText("筛选原生数据库中保存的居民名称。")
    ElseIf aOption == SelectedResidentOID
        SetInfoText("当前正在编辑的居民。可从右侧列表选择其他随从。")
    ElseIf aOption == GuardEnabledOID
        SetInfoText("只读。当被动守卫或主动守卫使用已设置的守卫地点时，该项会启用。")
    ElseIf aOption == ActiveGuardEnabledOID
        SetInfoText("选择原版的主动攻击型守卫 Package。关闭并保存后会将该地点切换回被动守卫，但不会删除守卫地点。")
    ElseIf aOption == ApplyOID
        SetInfoText("保存日程时间，并选择被动或主动守卫模式。守卫地点只能通过对话移除。")
    ElseIf aOption == RestoreOID
        SetInfoText("恢复默认日程时间，不改变任何 Package 的启用状态。")
    ElseIf aOption == CancelOID
        SetInfoText("放弃未应用的更改并关闭 MCM。")
    Else
        SetInfoText("普通日程的启用状态由对话控制。守卫“已启用”表示被动或主动守卫已启用，“主动守卫”用于选择攻击型模式。日程可以跨越午夜，但开始与结束时间不能相同。")
    EndIf
EndEvent

State ResidentRow0
    Event OnSelectST()
        SelectVisibleResident(0)
    EndEvent
    Event OnHighlightST()
        SetInfoText("选择 " + ResidentName0 + "。")
    EndEvent
EndState

State ResidentRow1
    Event OnSelectST()
        SelectVisibleResident(1)
    EndEvent
    Event OnHighlightST()
        SetInfoText("选择 " + ResidentName1 + "。")
    EndEvent
EndState

State ResidentRow2
    Event OnSelectST()
        SelectVisibleResident(2)
    EndEvent
    Event OnHighlightST()
        SetInfoText("选择 " + ResidentName2 + "。")
    EndEvent
EndState

State ResidentRow3
    Event OnSelectST()
        SelectVisibleResident(3)
    EndEvent
    Event OnHighlightST()
        SetInfoText("选择 " + ResidentName3 + "。")
    EndEvent
EndState

State ResidentRow4
    Event OnSelectST()
        SelectVisibleResident(4)
    EndEvent
    Event OnHighlightST()
        SetInfoText("选择 " + ResidentName4 + "。")
    EndEvent
EndState

State ResidentRow5
    Event OnSelectST()
        SelectVisibleResident(5)
    EndEvent
    Event OnHighlightST()
        SetInfoText("选择 " + ResidentName5 + "。")
    EndEvent
EndState

State ResidentRow6
    Event OnSelectST()
        SelectVisibleResident(6)
    EndEvent
    Event OnHighlightST()
        SetInfoText("选择 " + ResidentName6 + "。")
    EndEvent
EndState

State ResidentRow7
    Event OnSelectST()
        SelectVisibleResident(7)
    EndEvent
    Event OnHighlightST()
        SetInfoText("选择 " + ResidentName7 + "。")
    EndEvent
EndState

State ResidentRow8
    Event OnSelectST()
        SelectVisibleResident(8)
    EndEvent
    Event OnHighlightST()
        SetInfoText("选择 " + ResidentName8 + "。")
    EndEvent
EndState

State ResidentRow9
    Event OnSelectST()
        SelectVisibleResident(9)
    EndEvent
    Event OnHighlightST()
        SetInfoText("选择 " + ResidentName9 + "。")
    EndEvent
EndState

State ResidentPreviousPage
    Event OnSelectST()
        If CurrentResidentPage > 0
            CurrentResidentPage -= 1
            ForcePageReset()
        EndIf
    EndEvent
    Event OnHighlightST()
        SetInfoText("显示上一页居民。")
    EndEvent
EndState

State ResidentNextPage
    Event OnSelectST()
        If ((CurrentResidentPage + 1) * ResidentsPerPage) < TotalResidentMatches
            CurrentResidentPage += 1
            ForcePageReset()
        EndIf
    EndEvent
    Event OnHighlightST()
        SetInfoText("显示下一页居民。")
    EndEvent
EndState
