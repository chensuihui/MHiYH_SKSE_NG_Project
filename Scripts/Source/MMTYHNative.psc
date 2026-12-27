Scriptname MMTYHNative Hidden

; Marker kinds:
; 0 = Home, 1 = Sleep, 2 = Work, 3 = Active Guard, 4 = Breakfast,
; 5 = Lunch, 6 = Dinner, 7 = Passive Guard. Kinds 3 and 7 share the Guard marker.
;
; Schedule activity masks:
; 1 = Home, 2 = Sleep, 4 = Work, 8 = Active Guard, 16 = Breakfast,
; 32 = Lunch, 64 = Dinner, 128 = Passive Guard

Int Function RegisterActor(Actor akActor, String asFullName) Global Native
Bool Function UnregisterActor(Actor akActor) Global Native
Bool Function IsRegistered(Actor akActor) Global Native
Int Function GetSlot(Actor akActor) Global Native
Int Function GetRegisteredCount() Global Native
; [registered count, match count, clamped page index, up to ten slot IDs]
Int[] Function GetResidentPage(Int aiPage, String asNameFilter = "") Global Native
Actor Function GetActorBySlot(Int aiSlot) Global Native
String Function GetResidentNameBySlot(Int aiSlot) Global Native
Int Function GetNextRegisteredSlot(Int aiAfterSlot, String asNameFilter = "") Global Native

Bool Function SetMarker(Actor akActor, Int aiKind, ObjectReference akMarker) Global Native
Bool Function SetMarkerLink(Actor akActor, Int aiKind, ObjectReference akMarker, Keyword akKeyword) Global Native
Bool Function ClearMarker(Actor akActor, Int aiKind) Global Native
Bool Function ClearMarkerLink(Actor akActor, Int aiKind, Keyword akKeyword) Global Native
ObjectReference Function GetMarker(Actor akActor, Int aiKind) Global Native
Bool Function HasMarker(Actor akActor, Int aiKind) Global Native

Bool Function SetSchedule(Actor akActor, Int aiKind, Int aiStartHour, Int aiEndHour, Bool abEnabled, Float afRadius) Global Native
Bool Function SetScheduleEnabled(Actor akActor, Int aiKind, Bool abEnabled) Global Native
Bool Function SetActivitySchedules(Actor akActor, Bool abBreakfastEnabled, Int aiBreakfastStartHour, Int aiBreakfastEndHour, Bool abLunchEnabled, Int aiLunchStartHour, Int aiLunchEndHour, Bool abDinnerEnabled, Int aiDinnerStartHour, Int aiDinnerEndHour, Bool abSleepEnabled, Int aiSleepStartHour, Int aiSleepEndHour, Bool abWorkEnabled, Int aiWorkStartHour, Int aiWorkEndHour, Bool abGuardEnabled, Bool abActiveGuardEnabled, Int aiGuardStartHour, Int aiGuardEndHour) Global Native
; 0 = Guard location off, 1 = passive guard, 2 = active guard.
; MCM uses only modes 1/2; mode 0 is used when dialogue removes the location.
Bool Function SetGuardMode(Actor akActor, Int aiMode) Global Native
Bool Function ResetActivitySchedules(Actor akActor) Global Native
Int Function GetScheduleStart(Actor akActor, Int aiKind) Global Native
Int Function GetScheduleEnd(Actor akActor, Int aiKind) Global Native
Bool Function IsScheduleEnabled(Actor akActor, Int aiKind) Global Native
Float Function GetScheduleRadius(Actor akActor, Int aiKind) Global Native

; Rebuilds the deduplicated dirty set and advances scheduleGeneration.
Int Function BuildScheduleChangeQueue(Bool abForceFullSync = False) Global Native

; A batch may only pop work from the generation it started with.
Int Function PopScheduleChangedSlot(Int aiExpectedGeneration) Global Native

; Recomputed from authoritative Database schedules and the current game clock.
Int Function GetDesiredAliasMask(Int aiSlot) Global Native

; Compares a freshly-read desired mask with committed appliedMask. A pending
; full sync returns all eight flags for a sufficiently new generation.
Int Function GetChangedAliasMask(Int aiSlot, Int aiDesiredMask, Int aiWorkGeneration) Global Native
Int Function GetCommittedAppliedAliasMask(Int aiSlot) Global Native

Int Function GetScheduleGeneration() Global Native
Bool Function HasPendingScheduleChanges(Int aiExpectedGeneration) Global Native

; Commit only after every Alias operation for the Slot succeeds.
Bool Function CommitAppliedAliasMask(Int aiSlot, Int aiAppliedMask, Int aiWorkGeneration) Global Native
Function RejectScheduleChange(Int aiSlot, Int aiWorkGeneration) Global Native
Function InvalidateAllAppliedAliasMasks() Global Native
Float Function GetHoursUntilNextScheduleBoundary() Global Native

Bool Function PollGameTimeDiscontinuity() Global Native
Function ResetGameTimeBaseline() Global Native
Bool Function MaskContains(Int aiMask, Int aiFlag) Global Native

Bool Function AreHomePackagesAllowed(Actor akActor) Global Native
Function ResetDatabase() Global Native
