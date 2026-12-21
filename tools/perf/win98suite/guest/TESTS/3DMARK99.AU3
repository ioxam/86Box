; 3dmark99: 3DMark 99 Max Pro, a benchmark of [3dmark99] tests: "all" (the 26 tests
; of the default benchmark) or test groups separated by commas: game1, game2, cpu,
; fill, texture, filter, polygons, quality, bump (default "all"). Display settings
; are 3DMark's defaults (800x600, 16-bit, Voodoo3 D3D, Intel processor
; optimizations); title screens between tests off.
; Results from the Overall Score dialog: 3dm99_score (3DMarks, with both game
; tests), 3dm99_cpu (CPU 3DMarks, from the Synthetic CPU 3D Speed test);
; 3dm99_ms (guest GetTickCount, Benchmark to the score). The per-test numbers are
; only in the Result Browser's grid, which AutoIt cannot read.
Func Test3DMark99()
	Local $dir = "C:\Program Files\3DMark 99 Max"
	Local $sel = JobOpt("3dmark99", "tests", "all")
	Local $timeout = Number(JobOpt("3dmark99", "timeout_s", "3600"))
	Local $pid = Run('"' & $dir & '\3dmark.exe"', $dir)
	If $pid = 0 Or Not WinWait("3DMark 99 Max", "Welcome to 3DMark 99 Max", 120) Then
		Result("3dm99_error", "3DMark 99 did not start")
		Return
	EndIf
	Sleep(2000)
	ControlClick("3DMark 99 Max", "Welcome to 3DMark 99 Max", "&New 3DMark Benchmark")
	If Not WinWait("3DMark 99 Max Pro - ", "Selected Tests", 60) Then
		Result("3dm99_error", "no benchmark project")
		ProcessClose($pid)
		Return
	EndIf
	Local $project = WinGetHandle("3DMark 99 Max Pro - ", "Selected Tests")
	Sleep(2000)

	; Options ("Ch&ange..."): no title screens between tests.
	ControlClick($project, "", "Ch&ange...")
	If WinWait("Options", "Disable title screens", 20) Then
		ControlCommand("Options", "Disable title screens", "&Disable title screens between tests", "Check", "")
		ControlClick("Options", "Disable title screens", "OK")
		WinWaitClose("Options", "Disable title screens", 10)
	Else
		LogStep("3dmark99", "no Options dialog: title screens stay on")
	EndIf
	Sleep(1000)

	; Select Tests ("&Change...").
	ControlClick($project, "", "&Change...")
	If Not WinWait("Select Tests", "", 20) Then
		Result("3dm99_error", "no Select Tests dialog")
		ProcessClose($pid)
		Return
	EndIf
	If $sel = "all" Then
		ControlClick("Select Tests", "", "Select &All")
	Else
		ControlClick("Select Tests", "", "&Clear")
		Local $names = StringSplit($sel, ",")
		For $i = 1 To $names[0]
			Local $box = Dm99Box(StringStripWS($names[$i], 3))
			If $box = "" Then
				Result("3dm99_error", "unknown test group '" & $names[$i] & "'")
				ContinueLoop
			EndIf
			ControlCommand("Select Tests", "", $box, "Check", "")
		Next
	EndIf
	Sleep(500)
	LogStep("3dmark99", "Select Tests: " & OneLine(WinGetText("Select Tests")))
	ControlClick("Select Tests", "", "OK")
	WinWaitClose("Select Tests", "", 10)
	Sleep(1000)

	ControlClick($project, "", "&Benchmark")
	Local $t0 = Tick()
	LogStep("begin", "3dmark99")
	Local $t = TimerInit(), $done = 0
	; The Overall Score dialog ends a run that has a 3DMark score (the game tests
	; selected); without them 3DMark opens the Result Browser instead.
	Local $browser = 0
	While ProcessExists($pid) And TimerDiff($t) < $timeout * 1000
		Local $list = WinList("3DMark 99 Max Overall Score")
		For $i = 1 To $list[0][0]
			If WinGetProcess($list[$i][1]) = $pid Then $done = $list[$i][1]
		Next
		If $done <> 0 Then ExitLoop
		; The Result Browser is a process of its own, not 3DMark's.
		$list = WinList("Result Browser")
		If $list[0][0] > 0 Then $browser = $list[1][1]
		If $browser <> 0 Then ExitLoop
		Sleep(2000)
	WEnd
	LogStep("end", "3dmark99")
	Result("3dm99_ms", Tick() - $t0)
	If $browser <> 0 Then
		LogStep("3dmark99", "Result Browser (no 3DMark score for these tests)")
		ProcessClose(WinGetProcess($browser))
		ProcessClose($pid)
		Return
	EndIf
	If $done = 0 Then
		Result("3dm99_error", "no Overall Score dialog")
		ProcessClose($pid)
		Return
	EndIf
	Sleep(2000)

	; The dialog's statics: ... "3DMark Score", <score or N/A>, ... "CPU 3DMarks", <score>.
	Local $lines = StringSplit(StringReplace(WinGetText($done), @CR, ""), @LF)
	For $i = 1 To $lines[0] - 1
		Local $label = StringStripWS($lines[$i], 3)
		If $label <> "3DMark Score" And $label <> "CPU 3DMarks" Then ContinueLoop
		For $j = $i + 1 To $lines[0]
			Local $v = StringStripWS($lines[$j], 3)
			If StringRegExp($v, "^[0-9]+$") Then
				If $label = "3DMark Score" Then
					Result("3dm99_score", $v)
				Else
					Result("3dm99_cpu", $v)
				EndIf
				ExitLoop
			EndIf
			If $v = "N/A" Then ExitLoop
		Next
	Next

	ProcessClose($pid)
EndFunc

; The Select Tests check box of a test group.
Func Dm99Box($name)
	Switch $name
		Case "game1"
			Return "&Game 1 - Race"
		Case "game2"
			Return "Ga&me 2 - First Person"
		Case "cpu"
			Return "&Synthetic CPU 3D Speed"
		Case "fill"
			Return "&Fill Rate"
		Case "texture"
			Return "T&exture Rendering Speed"
		Case "filter"
			Return "&Texture Filtering Speed"
		Case "polygons"
			Return "&n Pixel Polygons"
		Case "quality"
			Return "&Image Quality"
		Case "bump"
			Return "&Bump Mapping"
	EndSwitch
	Return ""
EndFunc
