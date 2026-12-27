Scriptname MHiYHController Hidden

String Function GetPluginName() Global
    Return "MHiYH.esl"
EndFunction


Faction Function GetHasHomeFaction() Global
    Return Game.GetFormFromFile(0x00000800, GetPluginName()) as Faction
EndFunction

Keyword Function GetMarkerKeyword(Int aiKind) Global
    If aiKind == 0
        Return Game.GetFormFromFile(0x00000801, GetPluginName()) as Keyword
    ElseIf aiKind == 1
        Return Game.GetFormFromFile(0x00000802, GetPluginName()) as Keyword
    ElseIf aiKind == 2
        Return Game.GetFormFromFile(0x00000803, GetPluginName()) as Keyword
    ElseIf aiKind == 3 || aiKind == 7
        ; Active and passive Guard share the same linked-reference target.
        Return Game.GetFormFromFile(0x00000804, GetPluginName()) as Keyword
    ElseIf aiKind == 4
        Return Game.GetFormFromFile(0x00000812, GetPluginName()) as Keyword
    ElseIf aiKind == 5
        Return Game.GetFormFromFile(0x00000813, GetPluginName()) as Keyword
    ElseIf aiKind == 6
        Return Game.GetFormFromFile(0x00000814, GetPluginName()) as Keyword
    EndIf
    Return None
EndFunction

Quest Function GetHomeQuest() Global
    Return Game.GetFormFromFile(0x0000080D, GetPluginName()) as Quest
EndFunction

Quest Function GetSleepQuest() Global
    Return Game.GetFormFromFile(0x0000080E, GetPluginName()) as Quest
EndFunction

Quest Function GetWorkQuest() Global
    Return Game.GetFormFromFile(0x0000080F, GetPluginName()) as Quest
EndFunction

Quest Function GetGuardQuest() Global
    Return Game.GetFormFromFile(0x00000810, GetPluginName()) as Quest
EndFunction

Quest Function GetPassiveGuardQuest() Global
    Return Game.GetFormFromFile(0x0000081C, GetPluginName()) as Quest
EndFunction

Quest Function GetBreakfastQuest() Global
    Return Game.GetFormFromFile(0x00000818, GetPluginName()) as Quest
EndFunction

Quest Function GetLunchQuest() Global
    Return Game.GetFormFromFile(0x00000819, GetPluginName()) as Quest
EndFunction

Quest Function GetDinnerQuest() Global
    Return Game.GetFormFromFile(0x0000081A, GetPluginName()) as Quest
EndFunction

Quest Function GetKindQuest(Int aiKind) Global
    If aiKind == 0
        Return GetHomeQuest()
    ElseIf aiKind == 1
        Return GetSleepQuest()
    ElseIf aiKind == 2
        Return GetWorkQuest()
    ElseIf aiKind == 3
        Return GetGuardQuest()
    ElseIf aiKind == 4
        Return GetBreakfastQuest()
    ElseIf aiKind == 5
        Return GetLunchQuest()
    ElseIf aiKind == 6
        Return GetDinnerQuest()
    ElseIf aiKind == 7
        Return GetPassiveGuardQuest()
    EndIf
    Return None
EndFunction

MHiYHScheduleManager Function GetScheduleManager() Global
    Quest homeQuest = GetHomeQuest()
    If homeQuest == None
        Return None
    EndIf

    If !homeQuest.IsRunning()
        homeQuest.Start()
    EndIf

    ; Alias ID 1003 is the persistent Player alias used by the scheduler.
    Return homeQuest.GetAlias(1003) as MHiYHScheduleManager
EndFunction

Function RequestScheduleRefresh(Bool abForceFullSync = False) Global
    MHiYHScheduleManager manager = GetScheduleManager()
    If manager != None
        manager.RequestRefresh(abForceFullSync)
    EndIf
EndFunction

ReferenceAlias Function GetResidentAlias(Quest akQuest, Int aiSlot) Global
    If akQuest == None
        Return None
    EndIf
    If aiSlot < 0 || aiSlot >= 1000
        Return None
    EndIf

    ; Every split quest preserves the same managed Alias IDs 3..1002.
    Return akQuest.GetAlias(aiSlot + 3) as ReferenceAlias
EndFunction

ObjectReference Function GetRegistryBlankRef() Global
    Quest homeQuest = GetHomeQuest()
    If homeQuest == None
        Return None
    EndIf

    If !homeQuest.IsRunning()
        homeQuest.Start()
    EndIf

    ; Alias ID 1005 is the shared nameless XMarker used to invalidate
    ; Skyrim's cached <Alias=ResidentXXX> family-registry text.
    ReferenceAlias blankAlias = homeQuest.GetAlias(1005) as ReferenceAlias
    If blankAlias == None
        Return None
    EndIf

    ObjectReference blankRef = blankAlias.GetReference()
    If blankRef == None
        Static markerBase = Game.GetFormFromFile(0x0000003B, "Skyrim.esm") as Static
        Actor playerRef = Game.GetPlayer()
        If markerBase == None || playerRef == None
            Return None
        EndIf

        blankRef = playerRef.PlaceAtMe(markerBase, 1, True, True)
        If blankRef != None
            blankAlias.ForceRefTo(blankRef)
        EndIf
    EndIf

    Return blankRef
EndFunction

Bool Function EnsureKindAlias(Actor akActor, Int aiSlot, Int aiKind) Global
    If akActor == None
        Return False
    EndIf
    If aiKind < 0 || aiKind > 7
        Return False
    EndIf

    Quest kindQuest = GetKindQuest(aiKind)
    If kindQuest == None
        Return False
    EndIf

    If !kindQuest.IsRunning()
        kindQuest.Start()
    EndIf

    ReferenceAlias residentAlias = GetResidentAlias(kindQuest, aiSlot)
    If residentAlias == None
        Return False
    EndIf

    ; Repeated Set Home/Sleep/Work/Guard/Breakfast/Lunch/Dinner uses the same DLL slot and therefore
    ; the same ResidentXXX Alias in each quest. ForceRefTo replaces, rather
    ; than allocates, an alias assignment.
    residentAlias.ForceRefTo(akActor)
    Return residentAlias.GetReference() == akActor
EndFunction

Bool Function ClearKindAlias(Int aiSlot, Int aiKind) Global
    If aiKind < 0 || aiKind > 7
        Return False
    EndIf

    Quest kindQuest = GetKindQuest(aiKind)
    If kindQuest == None
        Return False
    EndIf

    ; A stopped Quest has no live package Alias to clear. Do not start an
    ; optional schedule Quest merely to prove that its Alias is empty.
    If !kindQuest.IsRunning()
        Return True
    EndIf

    ReferenceAlias residentAlias = GetResidentAlias(kindQuest, aiSlot)
    If residentAlias == None
        Return False
    EndIf

    If aiKind == 0
        ; Home aliases are the family-registry text source. Clear() alone can
        ; leave the old actor name cached in the BOOK, so replace it with the
        ; shared nameless XMarker exactly as MMT does.
        ObjectReference blankRef = GetRegistryBlankRef()
        If blankRef != None
            residentAlias.ForceRefTo(blankRef)
            Return residentAlias.GetReference() == blankRef
        EndIf
    EndIf

    residentAlias.Clear()
    Return residentAlias.GetReference() == None
EndFunction

ObjectReference Function CreateMarkerAtPlayer() Global
    Static markerBase = Game.GetFormFromFile(0x0000003B, "Skyrim.esm") as Static
    Actor playerRef = Game.GetPlayer()
    If markerBase == None || playerRef == None
        Return None
    EndIf

    ; Force-persistent references are serialized by the DLL and restored as
    ; Named Linked Reference package targets after loading a save.
    Return playerRef.PlaceAtMe(markerBase, 1, True, False)
EndFunction

Function ApplyDefaultSchedules(Actor akActor) Global
    If akActor == None
        Return
    EndIf

    ; Home is always available as the lowest-priority fallback. Optional
    ; schedules remain disabled until their corresponding area is configured.
    MMTYHNative.SetSchedule(akActor, 0, 0, 24, True, 1024.0)
    MMTYHNative.SetSchedule(akActor, 1, 22, 7, False, 256.0)
    MMTYHNative.SetSchedule(akActor, 2, 9, 17, False, 512.0)
    ; Kind 3 is active Guard; kind 7 is passive Guard. Both use the same marker.
    MMTYHNative.SetSchedule(akActor, 3, 7, 22, False, 512.0)
    MMTYHNative.SetSchedule(akActor, 7, 7, 22, False, 512.0)
    MMTYHNative.SetSchedule(akActor, 4, 7, 8, False, 256.0)
    MMTYHNative.SetSchedule(akActor, 5, 12, 13, False, 256.0)
    MMTYHNative.SetSchedule(akActor, 6, 18, 19, False, 256.0)
EndFunction

Function RestoreMarkerLink(Actor akActor, Int aiKind, ObjectReference akOldMarker, Keyword akKeyword) Global
    If akActor == None || akKeyword == None
        Return
    EndIf

    If akOldMarker != None
        MMTYHNative.SetMarkerLink(akActor, aiKind, akOldMarker, akKeyword)
    Else
        MMTYHNative.ClearMarkerLink(akActor, aiKind, akKeyword)
    EndIf
EndFunction

String Function GetResidentFullName(Actor akActor) Global
    If akActor == None
        Return ""
    EndIf

    ; Read the generated base first. This is important for leveled/template
    ; actors and is not affected by the Resident quest alias display name.
    ActorBase residentBase = akActor.GetLeveledActorBase()
    If residentBase != None
        String residentName = residentBase.GetName()
        If residentName != ""
            Return residentName
        EndIf
    EndIf

    ; Fixed NPCs normally resolve here. Keep this only as a base-record
    ; fallback; do not use Actor.GetDisplayName(), which can return "Resident"
    ; while the actor is held by the resident alias.
    residentBase = akActor.GetActorBase()
    If residentBase != None
        String baseName = residentBase.GetName()
        If baseName != ""
            Return baseName
        EndIf
    EndIf

    Return ""
EndFunction

Bool Function MarkHome(Actor akActor) Global
    If akActor == None
        Return False
    EndIf

    If !akActor.IsPlayerTeammate()
        Return False
    EndIf

    Bool wasRegistered = MMTYHNative.IsRegistered(akActor)
    String residentFullName = GetResidentFullName(akActor)
    Int slot = MMTYHNative.RegisterActor(akActor, residentFullName)
    If slot < 0
        Debug.Notification("MHiYH: resident capacity (1000) is full.")
        Return False
    EndIf

    Keyword homeKeyword = GetMarkerKeyword(0)
    ObjectReference markerRef = CreateMarkerAtPlayer()
    If markerRef == None || homeKeyword == None
        If markerRef != None
            markerRef.Delete()
        EndIf
        If !wasRegistered
            MMTYHNative.UnregisterActor(akActor)
        EndIf
        Return False
    EndIf

    ObjectReference oldHomeMarker = MMTYHNative.GetMarker(akActor, 0)
    If !MMTYHNative.SetMarkerLink(akActor, 0, markerRef, homeKeyword)
        markerRef.Delete()
        If !wasRegistered
            MMTYHNative.UnregisterActor(akActor)
        EndIf
        Return False
    EndIf

    If !EnsureKindAlias(akActor, slot, 0)
        RestoreMarkerLink(akActor, 0, oldHomeMarker, homeKeyword)
        markerRef.Delete()
        If !wasRegistered
            ClearKindAlias(slot, 0)
            MMTYHNative.UnregisterActor(akActor)
        EndIf
        Return False
    EndIf

    If oldHomeMarker != None && oldHomeMarker != markerRef
        oldHomeMarker.Delete()
    EndIf

    If !wasRegistered
        ApplyDefaultSchedules(akActor)
    EndIf

    Faction hasHome = GetHasHomeFaction()
    If hasHome != None && !akActor.IsInFaction(hasHome)
        akActor.AddToFaction(hasHome)
    EndIf

    RequestScheduleRefresh(False)
    akActor.EvaluatePackage()
    Return True
EndFunction

Function DeleteMarker(Actor akActor, Int aiKind) Global
    If akActor == None
        Return
    EndIf

    ObjectReference oldMarker = MMTYHNative.GetMarker(akActor, aiKind)
    Keyword markerKeyword = GetMarkerKeyword(aiKind)

    If markerKeyword != None
        MMTYHNative.ClearMarkerLink(akActor, aiKind, markerKeyword)
    Else
        MMTYHNative.ClearMarker(akActor, aiKind)
    EndIf

    If oldMarker != None
        oldMarker.Delete()
    EndIf
EndFunction

Bool Function SetAreaMarker(Actor akActor, Int aiKind) Global
    If akActor == None
        Return False
    EndIf
    If aiKind < 1 || aiKind > 6
        Return False
    EndIf
    If !MMTYHNative.HasMarker(akActor, 0)
        Return False
    EndIf

    Int slot = MMTYHNative.GetSlot(akActor)
    If slot < 0
        Return False
    EndIf

    Keyword markerKeyword = GetMarkerKeyword(aiKind)
    If markerKeyword == None
        Return False
    EndIf

    ; Transactional replacement: do not destroy the old location until both
    ; the new linked marker and the schedule enable operation succeed.
    ObjectReference oldMarker = MMTYHNative.GetMarker(akActor, aiKind)
    ObjectReference newMarker = CreateMarkerAtPlayer()
    If newMarker == None
        Return False
    EndIf

    If !MMTYHNative.SetMarkerLink(akActor, aiKind, newMarker, markerKeyword)
        newMarker.Delete()
        Return False
    EndIf

    ; Dialogue Guard setup always resets the shared location to Passive Guard.
    ; MCM can switch that location to Active Guard and back to Passive Guard, but
    ; only dialogue can disable/delete the Guard location. Other activities keep
    ; their existing behavior.
    Bool scheduleEnabled = False
    If aiKind == 3
        scheduleEnabled = MMTYHNative.SetGuardMode(akActor, 1)
    Else
        scheduleEnabled = MMTYHNative.SetScheduleEnabled(akActor, aiKind, True)
    EndIf

    If !scheduleEnabled
        RestoreMarkerLink(akActor, aiKind, oldMarker, markerKeyword)
        newMarker.Delete()
        Return False
    EndIf

    If oldMarker != None && oldMarker != newMarker
        oldMarker.Delete()
    EndIf

    RequestScheduleRefresh(False)
    ; If the activity is already active, this immediately retargets the
    ; running package to the newly-created marker.
    akActor.EvaluatePackage()
    Return True
EndFunction

Bool Function DisableArea(Actor akActor, Int aiKind) Global
    If akActor == None
        Return False
    EndIf
    If aiKind < 1 || aiKind > 6
        Return False
    EndIf

    Int slot = MMTYHNative.GetSlot(akActor)
    If slot < 0
        Return False
    EndIf

    ; Disable the native schedule first so a later game-time update cannot
    ; refill the Alias after the dialogue has removed this activity. Guard is a
    ; two-mode activity, so its dialogue disable operation turns both modes off.
    Bool aliasCleared = False
    If aiKind == 3
        If !MMTYHNative.SetGuardMode(akActor, 0)
            Return False
        EndIf

        Bool activeCleared = ClearKindAlias(slot, 3)
        Bool passiveCleared = ClearKindAlias(slot, 7)
        aliasCleared = activeCleared && passiveCleared
    Else
        If !MMTYHNative.SetScheduleEnabled(akActor, aiKind, False)
            Return False
        EndIf
        aliasCleared = ClearKindAlias(slot, aiKind)
    EndIf

    DeleteMarker(akActor, aiKind)
    RequestScheduleRefresh(False)
    akActor.EvaluatePackage()
    Return aliasCleared
EndFunction

Bool Function MoveHome(Actor akActor) Global
    If akActor == None || !MMTYHNative.HasMarker(akActor, 0)
        Return False
    EndIf

    Int slot = MMTYHNative.GetSlot(akActor)
    Keyword homeKeyword = GetMarkerKeyword(0)
    If slot < 0 || homeKeyword == None
        Return False
    EndIf

    ObjectReference oldHomeMarker = MMTYHNative.GetMarker(akActor, 0)
    ObjectReference newHomeMarker = CreateMarkerAtPlayer()
    If newHomeMarker == None
        Return False
    EndIf

    If !MMTYHNative.SetMarkerLink(akActor, 0, newHomeMarker, homeKeyword)
        newHomeMarker.Delete()
        Return False
    EndIf

    ; Do not force the Home quest Alias here. The native scheduler owns the
    ; one-active-package invariant. If Breakfast/Lunch/Dinner/Sleep/Work/Guard
    ; currently has priority, forcing Home would temporarily create a second
    ; active package without changing the scheduler's applied mask. The actor's
    ; linked-reference target is already updated by SetMarkerLink().

    If oldHomeMarker != None && oldHomeMarker != newHomeMarker
        oldHomeMarker.Delete()
    EndIf

    RequestScheduleRefresh(False)
    akActor.EvaluatePackage()
    Return True
EndFunction

Bool Function GoHome(Actor akActor) Global
    If akActor == None
        Return False
    EndIf

    ObjectReference homeMarker = MMTYHNative.GetMarker(akActor, 0)
    If homeMarker == None
        Return False
    EndIf

    Game.FastTravel(homeMarker)
    Return True
EndFunction

Bool Function GatherAllHomesHere() Global
    Actor playerRef = Game.GetPlayer()
    Quest homeQuest = GetHomeQuest()
    If playerRef == None || homeQuest == None
        Return False
    EndIf

    Bool changed = False
    Int slot = 0
    While slot < 1000
        ReferenceAlias residentAlias = GetResidentAlias(homeQuest, slot)
        If residentAlias != None
            Actor resident = residentAlias.GetActorReference()
            If resident != None && MMTYHNative.HasMarker(resident, 0)
                ObjectReference homeMarker = MMTYHNative.GetMarker(resident, 0)
                Keyword homeKeyword = GetMarkerKeyword(0)
                If homeMarker != None && homeKeyword != None
                    homeMarker.MoveTo(playerRef)
                    MMTYHNative.SetMarkerLink(resident, 0, homeMarker, homeKeyword)
                    resident.EvaluatePackage()
                    changed = True
                EndIf
            EndIf
        EndIf
        slot += 1
    EndWhile

    Return changed
EndFunction

Bool Function ForgetHome(Actor akActor) Global
    If akActor == None
        Return False
    EndIf

    Int slot = MMTYHNative.GetSlot(akActor)
    If slot < 0
        Faction staleFaction = GetHasHomeFaction()
        If staleFaction != None && akActor.IsInFaction(staleFaction)
            akActor.RemoveFromFaction(staleFaction)
        EndIf
        Return False
    EndIf

    ; Save/use the slot before UnregisterActor removes the database entry.
    ClearKindAlias(slot, 7)
    ClearKindAlias(slot, 6)
    ClearKindAlias(slot, 5)
    ClearKindAlias(slot, 4)
    ClearKindAlias(slot, 3)
    ClearKindAlias(slot, 2)
    ClearKindAlias(slot, 1)
    ClearKindAlias(slot, 0)

    DeleteMarker(akActor, 6)
    DeleteMarker(akActor, 5)
    DeleteMarker(akActor, 4)
    DeleteMarker(akActor, 3)
    DeleteMarker(akActor, 2)
    DeleteMarker(akActor, 1)
    DeleteMarker(akActor, 0)

    Faction hasHome = GetHasHomeFaction()
    If hasHome != None && akActor.IsInFaction(hasHome)
        akActor.RemoveFromFaction(hasHome)
    EndIf

    MMTYHNative.UnregisterActor(akActor)
    RequestScheduleRefresh(False)
    akActor.EvaluatePackage()
    Return True
EndFunction

Bool Function SendHome(Actor akActor) Global
    If akActor == None
        Return False
    EndIf

    If akActor.IsPlayerTeammate()
        Return False
    EndIf

    ObjectReference homeMarker = MMTYHNative.GetMarker(akActor, 0)
    If homeMarker == None
        Return False
    EndIf

    akActor.MoveTo(homeMarker)
    akActor.EvaluatePackage()
    Return True
EndFunction

Bool Function RepairActor(Actor akActor) Global
    If akActor == None
        Return False
    EndIf

    Faction hasHome = GetHasHomeFaction()
    If !MMTYHNative.HasMarker(akActor, 0)
        If hasHome != None && akActor.IsInFaction(hasHome)
            akActor.RemoveFromFaction(hasHome)
        EndIf
        Return False
    EndIf

    Int slot = MMTYHNative.GetSlot(akActor)
    If slot < 0
        Return False
    EndIf

    If !EnsureKindAlias(akActor, slot, 0)
        Return False
    EndIf

    ; Optional Alias membership is owned exclusively by the dynamic
    ; scheduler. Only clear stale aliases whose markers no longer exist.
    Int kind = 1
    While kind < 8
        If !MMTYHNative.HasMarker(akActor, kind)
            ClearKindAlias(slot, kind)
        EndIf
        kind += 1
    EndWhile

    kind = 0
    While kind < 7
        ObjectReference markerRef = MMTYHNative.GetMarker(akActor, kind)
        Keyword markerKeyword = GetMarkerKeyword(kind)
        If markerRef != None && markerKeyword != None
            MMTYHNative.SetMarkerLink(akActor, kind, markerRef, markerKeyword)
        EndIf
        kind += 1
    EndWhile

    If hasHome != None && !akActor.IsInFaction(hasHome)
        akActor.AddToFaction(hasHome)
    EndIf

    RequestScheduleRefresh(False)
    akActor.EvaluatePackage()
    Return True
EndFunction
