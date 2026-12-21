; finalreality: Final Reality 1.01 through its Advanced Options dialog: the tests in
; [finalreality] tests, "all" (the eight of the standard run) or a comma list of
; blur, chaos, pixel25, robots, fill, city, transfer2d, transfer3d (default "all");
; each test once (not 5 times), sound off, Direct3D on the Voodoo3, no AGP test.
; Results, from the Benchmark results tabs (FR.TXT, parsed by run.py): fr_score
; (Reality marks, with all eight), fr_3d, fr_2d, fr_bus (group Reality marks) and
; each test's raw speed (fr_robots_fps, fr_fill_mpixels, ...); fr_ms (guest
; GetTickCount for the run).
Func TestFinalReality()
	Local $dir = "C:\Program Files\Final Reality"
	Local $sel = JobOpt("finalreality", "tests", "all")
	Local $timeout = Number(JobOpt("finalreality", "timeout_s", "3600"))
	Local $pid = Run('"' & $dir & '\FR.exe"', $dir)
	If $pid = 0 Or Not WinWait("Final Reality License Agreement", "", 120) Then
		Result("fr_error", "Final Reality did not start")
		Return
	EndIf
	Sleep(1000)
	ControlClick("Final Reality License Agreement", "", "Accept")
	If Not WinWait("Final Reality Benchmark", "&Run benchmark", 60) Then
		Result("fr_error", "no main dialog")
		ProcessClose($pid)
		Return
	EndIf
	Sleep(2000)
	ControlClick("Final Reality Benchmark", "&Run benchmark", "Advanced &options")
	If Not WinWait("Advanced Options", "", 20) Then
		Result("fr_error", "no Advanced Options dialog")
		ProcessClose($pid)
		Return
	EndIf
	Local $adv = WinGetHandle("Advanced Options")
	Sleep(1000)
	Local $all = StringSplit("blur,chaos,pixel25,robots,fill,city,transfer2d,transfer3d", ",")
	For $i = 1 To $all[0]
		Local $on = ($sel = "all") Or StringInStr("," & $sel & ",", "," & $all[$i] & ",")
		If $on Then
			ControlCommand($adv, "", FrBox($all[$i]), "Check", "")
		Else
			ControlCommand($adv, "", FrBox($all[$i]), "UnCheck", "")
		EndIf
	Next
	ControlCommand($adv, "", "Run all tests &5 times", "UnCheck", "")
	ControlCommand($adv, "", "Run AGP test", "UnCheck", "")
	ControlCommand($adv, "", "Sound off", "Check", "")
	Local $state = ""
	For $i = 1 To $all[0]
		$state &= $all[$i] & "=" & ControlCommand($adv, "", FrBox($all[$i]), "IsChecked", "") & " "
	Next
	LogStep("finalreality", "tests " & $state & "x5=" & ControlCommand($adv, "", "Run all tests &5 times", "IsChecked", ""))

	ControlClick($adv, "", "&Run advanced benchmark")
	Local $t0 = Tick()
	LogStep("begin", "finalreality")
	; The run closes Advanced Options and opens a new one when it is over.
	Local $t = TimerInit(), $done = 0
	While ProcessExists($pid) And TimerDiff($t) < $timeout * 1000
		Local $now = WinGetHandle("Advanced Options")
		If Not @error And $now <> $adv And BitAND(WinGetState($now), 2) Then
			$adv = $now
			$done = 1
			ExitLoop
		EndIf
		Sleep(1000)
	WEnd
	LogStep("end", "finalreality")
	Result("fr_ms", Tick() - $t0)
	If Not $done Then
		Result("fr_error", "the run did not come back to Advanced Options")
		ProcessClose($pid)
		Return
	EndIf
	Sleep(2000)
	ControlClick($adv, "", "&Display results")
	Sleep(4000)
	If Not WinWait("Benchmark results", "", 20) Then
		Result("fr_error", "no Benchmark results dialog")
		ProcessClose($pid)
		Return
	EndIf
	Local $h = WinGetHandle("Benchmark results")
	; Four tabs: overall, 3D tests, 2D tests, bus transfer. Their text goes to
	; FR.TXT, one line a tab, for run.py to take apart (scores.parse_fr).
	Local $txt = ""
	For $tab = 1 To 4
		$txt &= "tab" & $tab & @TAB & OneLine(WinGetText($h)) & @CRLF
		If $tab = 2 Then
			LogStep("show", "finalreality")
			Sleep(12000)
			LogStep("hide", "finalreality")
		EndIf
		ControlCommand($h, "", "SysTabControl321", "TabRight", "")
		Sleep(1500)
	Next
	FileWrite($RES & "\FR.TXT", $txt)
	ProcessClose($pid)
EndFunc

Func FrBox($name)
	Switch $name
		Case "blur"
			Return "Radial blur"
		Case "chaos"
			Return "Chaos zoomer"
		Case "pixel25"
			Return "25 pixel"
		Case "robots"
			Return "Robots"
		Case "fill"
			Return "Fill rate"
		Case "city"
			Return "City scene"
		Case "transfer2d"
			Return "2D transfer rate test"
		Case "transfer3d"
			Return "3D transfer rate test"
	EndSwitch
	Return ""
EndFunc
