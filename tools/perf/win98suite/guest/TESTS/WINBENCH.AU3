; winbench: Ziff-Davis WinBench 99 1.0 in batch mode (ZDBUI32 /auto=<.zdr>): the
; test groups in [winbench] tests, separated by commas (default "business"):
;   cpu       CPUmark 99 (Processor/32-Bit)
;   fpu       FPU WinMark (Processor/Floating Point)
;   business  Business Graphics WinMark 99: GDI playback of three office suites, at
;             800x600 (the desktop's mode)
;   highend   High-End Graphics WinMark 99: GDI playback of seven applications, at
;             1024x768 (the batch file switches the mode, and back to 800x600 after)
;   disk      Business and High-End Disk WinMark 99
; WinBench exits when done; each step writes a text export, joined in WINBENCH.TXT.
; Results: parsed on the host from WINBENCH.TXT (scores.parse_winbench);
; winbench_ms (guest GetTickCount for the whole batch).
Func TestWinBench()
	Local $dir = "C:\Program Files\ZDBENCH"
	Local $groups = StringSplit(JobOpt("winbench", "tests", "business"), ",")
	Local $timeout = Number(JobOpt("winbench", "timeout_s", "3600"))
	Local $zdr = $BENCH & "\WINBENCH.ZDR"

	FileDelete($zdr)
	FileDelete($BENCH & "\WB1.TXT")
	FileDelete($BENCH & "\WB2.TXT")
	Local $f = FileOpen($zdr, 2)
	FileWriteLine($f, "[Config]")
	FileWriteLine($f, "Benchmark=WB99")
	FileWriteLine($f, "")
	FileWriteLine($f, "[Options]")
	FileWriteLine($f, "ExitBenchmark=True")
	FileWriteLine($f, "DemoMode=False")
	FileWriteLine($f, "SystemConfigurationCheck=False")
	FileWriteLine($f, "")

	; Steps: tests at the desktop's mode first, then High-End at 1024x768.
	Local $low = "", $high = False
	For $i = 1 To $groups[0]
		Local $g = StringStripWS($groups[$i], 3)
		Switch $g
			Case "cpu"
				$low &= "Processor/32-Bit=True" & @CRLF
			Case "fpu"
				$low &= "Processor/Floating Point=True" & @CRLF
			Case "business"
				$low &= "GDI Playback/Bus/Corel WordPerfect Suite 8=True" & @CRLF
				$low &= "GDI Playback/Bus/Lotus SmartSuite 97=True" & @CRLF
				$low &= "GDI Playback/Bus/Microsoft Office 97=True" & @CRLF
			Case "disk"
				$low &= "Disk Playback/Bus=True" & @CRLF
				$low &= "Disk Playback/HE=True" & @CRLF
			Case "highend"
				$high = True
			Case Else
				Result("winbench_error", "unknown test group '" & $g & "'")
				Return
		EndSwitch
	Next

	Local $n = 0, $sections = ""
	If $low <> "" Then
		$n += 1
		WbStep($f, $n, "SuiteLow", $BENCH & "\WB1", $n = 1)
		$sections &= "[SuiteLow]" & @CRLF & $low & @CRLF
	EndIf
	If $high Then
		$n += 1
		FileWriteLine($f, "[Step" & $n & "]")
		FileWriteLine($f, "ChangeScreen=1024,768,16")
		FileWriteLine($f, "")
		$n += 1
		WbStep($f, $n, "SuiteHigh", $BENCH & "\WB2", $n = 2)
		$sections &= "[SuiteHigh]" & @CRLF
		$sections &= "GDI Playback/HE/AVS/Express 3.4=True" & @CRLF
		$sections &= "GDI Playback/HE/FrontPage 98=True" & @CRLF
		$sections &= "GDI Playback/HE/MicroStation SE=True" & @CRLF
		$sections &= "GDI Playback/HE/Photoshop 4.0=True" & @CRLF
		$sections &= "GDI Playback/HE/Premiere 4.2=True" & @CRLF
		$sections &= "GDI Playback/HE/Sound Forge 4.0=True" & @CRLF
		$sections &= "GDI Playback/HE/Visual C++ 5.0=True" & @CRLF & @CRLF
		$n += 1
		FileWriteLine($f, "[Step" & $n & "]")
		FileWriteLine($f, "ChangeScreen=800,600,16")
		FileWriteLine($f, "")
	EndIf
	FileWrite($f, $sections)
	FileClose($f)
	LogStep("winbench", "batch: " & OneLine(FileRead($zdr)))

	Local $pid = Run('"' & $dir & '\UI32\ZDBUI32.EXE" /auto="' & $zdr & '"', $dir & "\UI32")
	If $pid = 0 Then
		Result("winbench_error", "ZDBUI32.EXE did not start")
		Return
	EndIf
	Local $t0 = Tick()
	LogStep("begin", "winbench")
	Local $t = TimerInit(), $seen = ""
	While ProcessExists($pid)
		If TimerDiff($t) > $timeout * 1000 Then
			Result("winbench_error", "timeout after " & $timeout & " s")
			ProcessClose($pid)
			ExitLoop
		EndIf
		; Log every window that shows up (a dialog would stop a batch run).
		Local $list = WinList()
		For $i = 1 To $list[0][0]
			Local $h = $list[$i][1]
			If $list[$i][0] = "" Or Not BitAND(WinGetState($h), 2) Then ContinueLoop
			If StringInStr($seen, "[" & $list[$i][0] & "]") Then ContinueLoop
			$seen &= "[" & $list[$i][0] & "]"
			LogStep("winbench", "window '" & $list[$i][0] & "' class=" & ClassOf($h) & ": " & OneLine(WinGetText($h)))
		Next
		If WbConfigProblem() = 1 Then
			Result("winbench_error", "system configuration problem (see STEPS.TXT)")
			ProcessClose($pid)
			ExitLoop
		EndIf
		Sleep(1000)
	WEnd
	LogStep("end", "winbench")
	Result("winbench_ms", Tick() - $t0)

	; One report: the exports of both steps, one after the other.
	Local $report = FileRead($BENCH & "\WB1.TXT") & FileRead($BENCH & "\WB2.TXT")
	If $report = "" Then
		Result("winbench_error", "no export")
		Return
	EndIf
	Local $out = FileOpen($RES & "\WINBENCH.TXT", 2)
	FileWrite($out, $report)
	FileClose($out)
EndFunc

; The System Configuration Problem wizard (shown even with
; SystemConfigurationCheck=False): its pages have their own titles; log each
; and go on with Next, then whatever ends it.
Func WbConfigProblem()
	Local $list = WinList()
	For $i = 1 To $list[0][0]
		Local $h = $list[$i][1]
		If Not BitAND(WinGetState($h), 2) Or ClassOf($h) <> "#32770" Then ContinueLoop
		Local $text = WinGetText($h)
		If Not StringInStr($text, "&Next >") Then ContinueLoop
		LogStep("winbench", "wizard '" & $list[$i][0] & "': " & OneLine($text))
		If ControlCommand($h, "", "&Next >", "IsEnabled", "") Then
			ControlClick($h, "", "&Next >")
		ElseIf ControlCommand($h, "", 12325, "IsEnabled", "") Then
			; The wizard's Finish button (property sheet control 0x3025).
			LogStep("winbench", "wizard: Finish")
			ControlClick($h, "", 12325)
		Else
			LogStep("winbench", "wizard: no Next or Finish (a requirement marked red)")
			Return 1
		EndIf
		Sleep(1500)
		Return 0
	Next
EndFunc

; A step that runs a suite section and exports its results to <export>.TXT (an
; export holds only the results of the step that wrote it).
Func WbStep($f, $n, $section, $export, $first)
	FileWriteLine($f, "[Step" & $n & "]")
	FileWriteLine($f, "SuiteSection=" & $section)
	If $first Then
		FileWriteLine($f, "ClearResults=True")
	Else
		FileWriteLine($f, "ClearResults=False")
	EndIf
	FileWriteLine($f, "TextFile=" & $export & ".TXT")
	FileWriteLine($f, "Common Properties:Halt On Errors=No")
	FileWriteLine($f, "Common Properties:Retry On Errors=1")
	FileWriteLine($f, "")
EndFunc
