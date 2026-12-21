; cinebench: Cinebench 2000 V1.0, [cinebench] tests = raytracing, shading_c4d and/or
; shading_gl (default "raytracing,shading_c4d"), one after the other.
; Cinebench draws its own controls, so they are clicked at fixed points of its window
; (it opens at 0,0, 800x572; points from an OCR of its screen). The scores come from
; its "Result To Clipboard" button: "Raytracing (Single   CPU): 6.83 CB".
; Results: cb_<test> (CB, Cinebench's own), cb_<test>_ms (guest GetTickCount from the
; click to the score in the clipboard; polled every 2 s, so +-2 s).
Func TestCinebench()
	Local $dir = "C:\Program Files\Cinebench 2000"
	Local $tests = StringSplit(JobOpt("cinebench", "tests", "raytracing,shading_c4d"), ",")
	Local $timeout = Number(JobOpt("cinebench", "timeout_s", "900"))

	Local $pid = Run('"' & $dir & '\Cinebench 2000.exe"', $dir)
	If $pid = 0 Or Not WinWait("CINEMA 4D", "", 60) Then
		Result("cb_error", "Cinebench did not start")
		Return
	EndIf
	Local $old = Opt("MouseCoordMode", 0) ; points relative to the Cinebench window

	; Ready when Result To Clipboard answers with its report.
	Local $t = TimerInit(), $clip = ""
	While Not StringInStr($clip, "Cinebench 2000")
		If TimerDiff($t) > 120000 Then
			Result("cb_error", "no report from Result To Clipboard after 120 s")
			CbQuit($pid, $old)
			Return
		EndIf
		Sleep(2000)
		$clip = CbReport()
	WEnd
	LogStep("cinebench", "ready after " & Round(TimerDiff($t) / 1000) & " s")

	For $i = 1 To $tests[0]
		Local $name = StringStripWS($tests[$i], 3)
		Local $x = 0, $y = 0, $label = ""
		Switch $name
			Case "shading_c4d"
				$x = 29
				$y = 161
				$label = "Shading (CINEMA 4D)"
			Case "shading_gl"
				$x = 30
				$y = 186
				$label = "Shading (OpenGL)"
			Case "raytracing"
				$x = 29
				$y = 211
				$label = "Raytracing (Single   CPU)"
			Case Else
				Result("cb_error", "unknown test '" & $name & "'")
				ContinueLoop
		EndSwitch
		WinActivate("CINEMA 4D")
		MouseClick("left", $x, $y, 1, 0)
		Local $t0 = Tick()
		LogStep("begin", "cb_" & $name)
		Local $score = ""
		$t = TimerInit()
		While $score = ""
			If TimerDiff($t) > $timeout * 1000 Then ExitLoop
			Sleep(2000)
			$score = CbScore(CbReport(), $label)
		WEnd
		LogStep("end", "cb_" & $name)
		If $score = "" Then
			Result("cb_error", $name & ": no score after " & $timeout & " s")
			ExitLoop
		EndIf
		Result("cb_" & $name, $score)
		Result("cb_" & $name & "_ms", Tick() - $t0)
	Next
	FileWrite($RES & "\CINEBENCH.TXT", CbReport())
	CbQuit($pid, $old)
EndFunc

; Press Result To Clipboard and return the clipboard.
Func CbReport()
	ClipPut("")
	WinActivate("CINEMA 4D")
	MouseClick("left", 170, 101, 1, 0)
	Sleep(500)
	Return ClipGet()
EndFunc

; "<label>: 6.83 CB" -> "6.83"; "" while it still reads "---".
Func CbScore($report, $label)
	Local $m = StringRegExp($report, StringReplace(StringReplace($label, "(", "\("), ")", "\)") & "\s*:\s*([\d.]+)\s*CB", 1)
	If @error Then Return ""
	Return $m[0]
EndFunc

Func CbQuit($pid, $mode)
	Opt("MouseCoordMode", $mode)
	ProcessClose($pid)
EndFunc
