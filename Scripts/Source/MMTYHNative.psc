Scriptname MMTYHNative Hidden

; Marker kinds:
; 0 = Home, 1 = Sleep, 2 = Work, 3 = Guard

Int Function RegisterActor(Actor akActor) Global Native
Bool Function UnregisterActor(Actor akActor) Global Native
Bool Function IsRegistered(Actor akActor) Global Native
Int Function GetSlot(Actor akActor) Global Native
Int Function GetRegisteredCount() Global Native

Bool Function SetMarker(Actor akActor, Int aiKind, ObjectReference akMarker) Global Native
Bool Function SetMarkerLink(Actor akActor, Int aiKind, ObjectReference akMarker, Keyword akKeyword) Global Native
Bool Function ClearMarker(Actor akActor, Int aiKind) Global Native
Bool Function ClearMarkerLink(Actor akActor, Int aiKind, Keyword akKeyword) Global Native
ObjectReference Function GetMarker(Actor akActor, Int aiKind) Global Native
Bool Function HasMarker(Actor akActor, Int aiKind) Global Native

Bool Function SetSchedule(Actor akActor, Int aiKind, Int aiStartHour, Int aiEndHour, Bool abEnabled, Float afRadius) Global Native
Int Function GetScheduleStart(Actor akActor, Int aiKind) Global Native
Int Function GetScheduleEnd(Actor akActor, Int aiKind) Global Native
Bool Function IsScheduleEnabled(Actor akActor, Int aiKind) Global Native
Float Function GetScheduleRadius(Actor akActor, Int aiKind) Global Native

Bool Function AreHomePackagesAllowed(Actor akActor) Global Native
Function ResetDatabase() Global Native
