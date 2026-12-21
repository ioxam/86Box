; 3dmark2000: 3DMark2000 Pro, a custom benchmark of [3dmark2000] tests: "all" (the 22
; tests of the default benchmark) or test groups separated by commas: game1, game2,
; cpu, fill, poly, texture, bump, quality (default "all"). Display settings are
; 3DMark's defaults (1024x768, 16-bit, Voodoo3 D3D, D3D software T&L); title screens
; between tests off unless [3dmark2000] titles=1.
; Results from Show Details' RESULTS rows: 3dm_score (3DMarks, with all game tests),
; 3dm_cpu_speed (CPU 3DMarks), 3dm_game_1_helicopter_low_detail (fps), ... ;
; 3dm_ms (guest GetTickCount, Benchmark to the score); 3DMARK2000.TXT.
Func Test3DMark2000()
	Local $dir = "C:\Program Files\MadOnion.com\3DMark2000"
	Local $sel = JobOpt("3dmark2000", "tests", "all")
	Local $timeout = Number(JobOpt("3dmark2000", "timeout_s", "3600"))

	Local $pid = Run('"' & $dir & '\3DMark2000.exe"', $dir)
	If $pid = 0 Or Not WinWait("3DMark2000", "Welcome to 3DMark2000", 120) Then
		Result("3dm_error", "3DMark2000 did not start")
		Return
	EndIf
	Sleep(2000)
	ControlClick("3DMark2000", "Welcome to 3DMark2000", "&New Custom Benchmark")
	If Not WinWait("3DMark2000 Pro - ", "Selected Tests", 60) Then
		Result("3dm_error", "no custom benchmark project")
		ProcessClose($pid)
		Return
	EndIf
	Local $project = WinGetHandle("3DMark2000 Pro - ", "Selected Tests")
	Sleep(2000)

	; Testing Options ("Ch&ange..."): no title screens between tests ([3dmark2000]
	; titles=1 keeps them). They show what comes next and are not timed.
	If JobOpt("3dmark2000", "titles", "0") = "0" Then
		ControlClick($project, "", "Ch&ange...")
		If WinWait("Options", "Disable title screens", 20) Then
			ControlCommand("Options", "Disable title screens", "&Disable title screens between tests", "Check", "")
			LogStep("3dmark2000", "title screens off: " & ControlCommand("Options", "Disable title screens", "&Disable title screens between tests", "IsChecked", ""))
			ControlClick("Options", "Disable title screens", "OK")
			WinWaitClose("Options", "Disable title screens", 10)
		Else
			LogStep("3dmark2000", "no Options dialog: title screens stay on")
		EndIf
		Sleep(1000)
	EndIf

	; Select Tests: its Change... button has no unique text; the project window is
	; maximized, so it is always at this screen point (from an OCR of the screen).
	WinActivate($project)
	MouseClick("left", 224, 361, 1, 0)
	If Not WinWait("Select Tests", "", 20) Then
		Result("3dm_error", "no Select Tests dialog")
		ProcessClose($pid)
		Return
	EndIf
	If $sel = "all" Then
		ControlClick("Select Tests", "", "Select &All")
	Else
		ControlClick("Select Tests", "", "&Clear")
		Local $names = StringSplit($sel, ",")
		For $i = 1 To $names[0]
			Local $box = DmBox(StringStripWS($names[$i], 3))
			If $box = "" Then
				Result("3dm_error", "unknown test group '" & $names[$i] & "'")
				ContinueLoop
			EndIf
			ControlCommand("Select Tests", "", $box, "Check", "")
		Next
	EndIf
	Sleep(500)
	LogStep("3dmark2000", "Select Tests: " & OneLine(WinGetText("Select Tests")))
	ControlClick("Select Tests", "", "OK")
	WinWaitClose("Select Tests", "", 10)
	Sleep(1000)

	ControlClick($project, "", "&Benchmark")
	Local $t0 = Tick()
	LogStep("begin", "3dmark2000")

	; The benchmark ends with the "3DMark2000 Overall Score" dialog.
	Local $t = TimerInit(), $done = 0
	While ProcessExists($pid) And TimerDiff($t) < $timeout * 1000
		Local $list = WinList("3DMark2000 Overall Score")
		For $i = 1 To $list[0][0]
			If WinGetProcess($list[$i][1]) = $pid Then $done = $list[$i][1]
		Next
		If $done <> 0 Then ExitLoop
		Sleep(2000)
	WEnd
	LogStep("end", "3dmark2000")
	Result("3dm_ms", Tick() - $t0)
	If $done = 0 Then
		Result("3dm_error", "no Overall Score dialog")
		ProcessClose($pid)
		Return
	EndIf
	Sleep(2000)

	; Show Details lists everything 3DMark would submit; keep its RESULTS rows only
	; (the rest is system information and the registration).
	ControlClick($done, "", "Show &Details")
	If Not WinWait("Details", "", 20) Then
		Result("3dm_error", "no Details window")
		ProcessClose($pid)
		Return
	EndIf
	Sleep(1000)
	Local $rows = ControlListView("Details", "", "SysListView321", "GetItemCount")
	Local $in = 0, $txt = ""
	For $r = 0 To $rows - 1
		Local $name = StringStripWS(ControlListView("Details", "", "SysListView321", "GetText", $r, 1), 3)
		If $name = "RESULTS" Then
			$in = 1
			ContinueLoop
		EndIf
		If Not $in Then ContinueLoop
		If $name = "SYSTEM" Then ExitLoop
		If $name = "" Or $name = "Platform:" Then ContinueLoop
		Local $value = StringStripWS(ControlListView("Details", "", "SysListView321", "GetText", $r, 2), 3)
		Local $unit = StringStripWS(ControlListView("Details", "", "SysListView321", "GetText", $r, 3), 3)
		$txt &= $name & " " & $value & " " & $unit & @CRLF
		If $value <> "N/A" Then Result(DmKey($name), $value)
	Next
	FileWrite($RES & "\3DMARK2000.TXT", $txt)
	ProcessClose($pid)
EndFunc

; "Game 1 - Helicopter - Low Detail:" -> "3dm_game_1_helicopter_low_detail"
Func DmKey($name)
	Local $k = StringLower(StringRegExpReplace(StringReplace($name, ":", ""), "[^A-Za-z0-9]+", "_"))
	$k = StringRegExpReplace($k, "^_+|_+$", "")
	If $k = "3dmark_result" Then Return "3dm_score"
	Return "3dm_" & $k
EndFunc

; The Select Tests check box of a test group.
Func DmBox($name)
	Switch $name
		Case "game1"
			Return "&Game 1 - Helicopter"
		Case "game2"
			Return "Ga&me 2 - Adventure"
		Case "cpu"
			Return "C&PU Speed"
		Case "fill"
			Return "&Fill Rate"
		Case "poly"
			Return "&High Polygon Count"
		Case "texture"
			Return "T&exture Rendering Speed"
		Case "bump"
			Return "&Bump Mapping"
		Case "quality"
			Return "&Image Quality"
	EndSwitch
	Return ""
EndFunc
