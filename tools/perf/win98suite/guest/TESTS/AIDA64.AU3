; aida64: AIDA64 Extreme's System Stability Test, for a fixed guest time: a steady
; load on the CPU, the FPU, the caches and memory at once, which AIDA64 checks as it
; goes. It gives no score: what counts is the host's speed over the window.
; [aida64] stress=cpu,fpu,cache,memory (default; also disk), seconds=N (default 60).
; Results: aida64_stress = ok or failed (AIDA64 saw a wrong result or stopped),
; aida64_ms (guest GetTickCount, start to stop); AIDA64.TXT is the test's own log.
Func TestAida64()
	Local $dir = "C:\Program Files\aida64extreme599"
	Local $stress = "," & StringReplace(JobOpt("aida64", "stress", "cpu,fpu,cache,memory"), " ", "") & ","
	Local $seconds = Number(JobOpt("aida64", "seconds", "60"))
	Local $title = "System Stability Test - AIDA64"
	Local $boxes[5][2] = [["cpu", "Stress CPU"],["fpu", "Stress FPU"],["cache", "Stress cache"],["memory", "Stress system memory"],["disk", "Stress local disks"]]

	Local $pid = Run('"' & $dir & '\aida64.exe"', $dir)
	If $pid = 0 Or Not WinWait("[CLASS:TAIDA64]", "", 90) Then
		Result("aida64_error", "AIDA64 did not start")
		Return
	EndIf
	; Its menus and toolbar are not standard ones: click the button (it is where it
	; is with the window at the top left), again if the window was not ready.
	Local $tries = 0
	While $tries < 6 And Not WinExists($title)
		Sleep(3000)
		WinActivate("[CLASS:TAIDA64]")
		WinMove("[CLASS:TAIDA64]", "", 0, 0)
		MouseClick("left", 174, 59, 1, 0)
		WinWait($title, "", 10)
		$tries += 1
	WEnd
	If Not WinExists($title) Then
		Result("aida64_error", "no stability test window")
		ProcessClose($pid)
		Return
	EndIf
	WinActivate($title)
	Sleep(2000)
	Local $on = ""
	For $i = 0 To 4
		Local $cmd = "UnCheck"
		If StringInStr($stress, "," & $boxes[$i][0] & ",") Then $cmd = "Check"
		ControlCommand($title, "", $boxes[$i][1], $cmd, "")
		Sleep(200)
		If ControlCommand($title, "", $boxes[$i][1], "IsChecked", "") Then $on &= $boxes[$i][0] & " "
	Next
	LogStep("aida64", "stress " & $on)

	Local $t0 = Tick()
	ControlClick($title, "", "&Start")
	LogStep("begin", "aida64")
	Local $t = TimerInit(), $state = "ok"
	While TimerDiff($t) < $seconds * 1000
		Sleep(1000)
		If Not ProcessExists($pid) Then
			$state = "exited"
			ExitLoop
		EndIf
	WEnd
	LogStep("end", "aida64")
	Result("aida64_ms", Tick() - $t0)
	; AIDA64 stops by itself on an error: then Stop is grey before we press it.
	If $state = "ok" And Not ControlCommand($title, "", "S&top", "IsEnabled", "") Then $state = "stopped"
	LogStep("show", "aida64")
	Sleep(11000)
	LogStep("hide", "aida64")
	ControlClick($title, "", "S&top")
	Sleep(3000)

	Local $txt = "stress: " & $on & @CRLF
	For $l = 1 To 2
		Local $n = ControlListView($title, "", "TListView" & $l, "GetItemCount")
		Local $c = ControlListView($title, "", "TListView" & $l, "GetSubItemCount")
		For $i = 0 To $n - 1
			$txt &= $l & ":"
			For $j = 0 To $c - 1
				$txt &= " " & ControlListView($title, "", "TListView" & $l, "GetText", $i, $j) & " |"
			Next
			$txt &= @CRLF
		Next
	Next
	FileWrite($RES & "\AIDA64.TXT", $txt)
	If StringInStr($txt, "fail") Or StringInStr($txt, "error") Then $state = "failed"
	Result("aida64_stress", $state)
	If $state <> "ok" Then Result("aida64_error", "stress test " & $state)
	ProcessClose($pid)
EndFunc
