Scriptname MHiYHScheduleManager extends ReferenceAlias

; One scheduler instance manages all 1000 native resident slots.
; Game-time updates handle normal schedule boundaries. A low-frequency
; real-time update detects direct GameHour edits and other discontinuities.
;
; Work is consumed in batches of at most 25 Slots. A refresh that arrives while
; one Slot is being applied immediately rebuilds native dirtySlots and advances
; scheduleGeneration. Each native generation prioritizes comparable residents
; from nearest to farthest using one player-position snapshot. The current Slot
; finishes atomically, then the old batch
; stops and processing resumes from the latest generation.

Float Property RealTimePollSeconds = 10.0 AutoReadOnly
Float Property MinimumGameHourDelay = 0.05 AutoReadOnly
Float Property BatchDelaySeconds = 0.10 AutoReadOnly
Int Property MaxSlotsPerBatch = 25 AutoReadOnly

Bool Processing = False
Bool PendingRefresh = False

Event OnInit()
    Utility.Wait(0.5)
    MMTYHNative.ResetGameTimeBaseline()
    RequestRefresh(True)
    RegisterForSingleUpdate(RealTimePollSeconds)
EndEvent

Event OnPlayerLoadGame()
    ; Do not trust a single-update registration restored from the save.
    UnregisterForUpdate()
    UnregisterForUpdateGameTime()

    Utility.Wait(0.5)
    MMTYHNative.ResetGameTimeBaseline()
    RequestRefresh(True)
    RegisterForSingleUpdate(RealTimePollSeconds)
EndEvent

Event OnUpdateGameTime()
    RequestRefresh(False)
EndEvent

Event OnUpdate()
    If MMTYHNative.PollGameTimeDiscontinuity()
        RequestRefresh(True)
    EndIf
    RegisterForSingleUpdate(RealTimePollSeconds)
EndEvent

Function RequestRefresh(Bool abForceFullSync = False)
    If Processing
        ; Build immediately instead of waiting for the old queue to drain. This
        ; advances generation and discards obsolete remaining work. The Slot
        ; already in progress is still allowed to finish and commit what it did.
        PendingRefresh = True
        MMTYHNative.BuildScheduleChangeQueue(abForceFullSync)
        Return
    EndIf

    ProcessSchedules(abForceFullSync)
EndFunction

Function ProcessSchedules(Bool abForceFullSync)
    If Processing
        RequestRefresh(abForceFullSync)
        Return
    EndIf

    Processing = True
    UnregisterForUpdateGameTime()

    MMTYHNative.BuildScheduleChangeQueue(abForceFullSync)

    Bool keepProcessing = True
    Bool retryNeeded = False

    While keepProcessing
        ; A refresh received during the previous batch has already rebuilt the
        ; native dirty set. Clear only the Papyrus notification flag here.
        PendingRefresh = False

        Int batchGeneration = MMTYHNative.GetScheduleGeneration()
        If batchGeneration <= 0
            retryNeeded = True
            keepProcessing = False
        Else
            Int processed = 0
            Bool generationChanged = False
            Int slot = MMTYHNative.PopScheduleChangedSlot(batchGeneration)

            While slot >= 0 && processed < MaxSlotsPerBatch && !generationChanged
                ; ApplyChangedSlot never stops halfway through one resident.
                If !ApplyChangedSlot(slot, batchGeneration)
                    retryNeeded = True
                EndIf

                processed += 1

                ; Only check cancellation after the complete Slot, including its
                ; success commit or failure rejection.
                If MMTYHNative.GetScheduleGeneration() != batchGeneration
                    generationChanged = True
                ElseIf processed < MaxSlotsPerBatch
                    slot = MMTYHNative.PopScheduleChangedSlot(batchGeneration)
                Else
                    slot = -1
                EndIf
            EndWhile

            Bool moreInGeneration = MMTYHNative.HasPendingScheduleChanges(batchGeneration)

            If generationChanged || PendingRefresh || moreInGeneration
                ; Yield between batches so Papyrus and AI work are spread across
                ; frames. New refresh events can run during this latent wait.
                Utility.Wait(BatchDelaySeconds)
            Else
                keepProcessing = False
            EndIf
        EndIf
    EndWhile

    Processing = False
    RegisterNextGameTimeUpdate(retryNeeded)
EndFunction

Bool Function ApplyChangedSlot(Int aiSlot, Int aiWorkGeneration)
    ; The queue stores only Slot IDs. Re-read the latest target immediately
    ; before touching Alias state so obsolete intermediate schedules are skipped.
    Int desiredMask = MMTYHNative.GetDesiredAliasMask(aiSlot)
    Int changedMask = MMTYHNative.GetChangedAliasMask(aiSlot, desiredMask, aiWorkGeneration)

    If desiredMask < 0 || changedMask < 0
        MMTYHNative.RejectScheduleChange(aiSlot, aiWorkGeneration)
        Return False
    EndIf

    ; A deduplicated dirty bit can become a no-op after an older in-flight Slot
    ; commits. Confirm the committed state without performing Alias operations.
    If changedMask == 0
        If MMTYHNative.CommitAppliedAliasMask(aiSlot, desiredMask, aiWorkGeneration)
            Return True
        EndIf

        MMTYHNative.RejectScheduleChange(aiSlot, aiWorkGeneration)
        Return False
    EndIf

    Actor resident = MMTYHNative.GetActorBySlot(aiSlot)
    Bool success = True
    Bool actorChanged = False

    If MMTYHNative.MaskContains(changedMask, 1)
        If MMTYHNative.MaskContains(desiredMask, 1)
            If !MHiYHController.EnsureKindAlias(resident, aiSlot, 0)
                success = False
            EndIf
        Else
            If !MHiYHController.ClearKindAlias(aiSlot, 0)
                success = False
            EndIf
        EndIf
        actorChanged = True
    EndIf

    If MMTYHNative.MaskContains(changedMask, 2)
        If MMTYHNative.MaskContains(desiredMask, 2)
            If !MHiYHController.EnsureKindAlias(resident, aiSlot, 1)
                success = False
            EndIf
        Else
            If !MHiYHController.ClearKindAlias(aiSlot, 1)
                success = False
            EndIf
        EndIf
        actorChanged = True
    EndIf

    If MMTYHNative.MaskContains(changedMask, 4)
        If MMTYHNative.MaskContains(desiredMask, 4)
            If !MHiYHController.EnsureKindAlias(resident, aiSlot, 2)
                success = False
            EndIf
        Else
            If !MHiYHController.ClearKindAlias(aiSlot, 2)
                success = False
            EndIf
        EndIf
        actorChanged = True
    EndIf

    If MMTYHNative.MaskContains(changedMask, 8)
        If MMTYHNative.MaskContains(desiredMask, 8)
            If !MHiYHController.EnsureKindAlias(resident, aiSlot, 3)
                success = False
            EndIf
        Else
            If !MHiYHController.ClearKindAlias(aiSlot, 3)
                success = False
            EndIf
        EndIf
        actorChanged = True
    EndIf

    If MMTYHNative.MaskContains(changedMask, 16)
        If MMTYHNative.MaskContains(desiredMask, 16)
            If !MHiYHController.EnsureKindAlias(resident, aiSlot, 4)
                success = False
            EndIf
        Else
            If !MHiYHController.ClearKindAlias(aiSlot, 4)
                success = False
            EndIf
        EndIf
        actorChanged = True
    EndIf

    If MMTYHNative.MaskContains(changedMask, 32)
        If MMTYHNative.MaskContains(desiredMask, 32)
            If !MHiYHController.EnsureKindAlias(resident, aiSlot, 5)
                success = False
            EndIf
        Else
            If !MHiYHController.ClearKindAlias(aiSlot, 5)
                success = False
            EndIf
        EndIf
        actorChanged = True
    EndIf

    If MMTYHNative.MaskContains(changedMask, 64)
        If MMTYHNative.MaskContains(desiredMask, 64)
            If !MHiYHController.EnsureKindAlias(resident, aiSlot, 6)
                success = False
            EndIf
        Else
            If !MHiYHController.ClearKindAlias(aiSlot, 6)
                success = False
            EndIf
        EndIf
        actorChanged = True
    EndIf


    If MMTYHNative.MaskContains(changedMask, 128)
        If MMTYHNative.MaskContains(desiredMask, 128)
            If !MHiYHController.EnsureKindAlias(resident, aiSlot, 7)
                success = False
            EndIf
        Else
            If !MHiYHController.ClearKindAlias(aiSlot, 7)
                success = False
            EndIf
        EndIf
        actorChanged = True
    EndIf

    ; appliedMask is committed only after all requested Alias operations have
    ; succeeded. EvaluatePackage is also deferred until the Slot is coherent.
    If success
        If actorChanged && resident != None
            resident.EvaluatePackage()
        EndIf

        If MMTYHNative.CommitAppliedAliasMask(aiSlot, desiredMask, aiWorkGeneration)
            Return True
        EndIf
    EndIf

    MMTYHNative.RejectScheduleChange(aiSlot, aiWorkGeneration)
    Return False
EndFunction

Function RegisterNextGameTimeUpdate(Bool abRetrySoon = False)
    Float delayHours = MMTYHNative.GetHoursUntilNextScheduleBoundary()

    If abRetrySoon
        delayHours = MinimumGameHourDelay
    ElseIf delayHours < 0.0
        Return
    ElseIf delayHours < MinimumGameHourDelay
        delayHours = MinimumGameHourDelay
    EndIf

    RegisterForSingleUpdateGameTime(delayHours)
EndFunction
