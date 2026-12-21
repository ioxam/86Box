; superpi: Super PI 1.1e, [superpi] digits (default 1M: 16K 32K ... 1M 2M ... 32M).
; Picks the digits in Calculate's "Setting" dialog, confirms the start message and
; waits for the "Finish" message. superpi_ms is the guest's GetTickCount from the
; start confirmation to the Finish message; superpi_rec_s is Super PI's own time
; from pi_rec.txt (whole seconds).
Func TestSuperPI()
	Local $dir = "C:\Program Files\SUPER_PI"
	Local $digits = JobOpt("superpi", "digits", "1M")
	Local $timeout = Number(JobOpt("superpi", "timeout_s", "1800"))

	FileDelete($dir & "\pi_rec.txt")
	FileDelete($dir & "\pi_data.txt")
	Local $pid = Run('"' & $dir & '\SUPER_PI.EXE"', $dir)
	If $pid = 0 Or Not WinWait("Super PI", "", 30) Then
		Result("superpi_error", "Super PI did not start")
		Return
	EndIf
	LogStep("superpi", "started")

	WinMenuSelectItem("Super PI", "", "Calculate(&C)")
	If Not WinWait("Setting", "Select digits", 30) Then
		Result("superpi_error", "no Setting dialog")
		ProcessClose($pid)
		Return
	EndIf
	; The items have leading spaces ("  16K"), so find the index by trimmed text.
	Local $combo = ControlGetHandle("Setting", "Select digits", "ComboBox1")
	Local $n = DllCall("user32.dll", "int", "SendMessageA", "hwnd", $combo, "int", 0x146, "int", 0, "int", 0) ; CB_GETCOUNT
	Local $items = ""
	For $i = 0 To $n[0] - 1
		Local $r = DllCall("user32.dll", "int", "SendMessageA", "hwnd", $combo, "int", 0x148, "int", $i, "str", "") ; CB_GETLBTEXT
		$items &= StringStripWS($r[4], 8) & " "
		If StringStripWS($r[4], 8) = $digits Then ControlCommand("Setting", "Select digits", "ComboBox1", "SetCurrentSelection", $i)
	Next
	LogStep("superpi", "choices " & $items)
	Local $got = ControlCommand("Setting", "Select digits", "ComboBox1", "GetCurrentSelection", "")
	LogStep("superpi", "digits " & $got)
	If StringStripWS($got, 8) <> $digits Then
		Result("superpi_error", "could not select " & $digits & " (got '" & $got & "')")
		ProcessClose($pid)
		Return
	EndIf
	ControlClick("Setting", "Select digits", "Button1")

	; "Now start to calculate ... digits of PI." waits for OK; the run starts on OK.
	Local $start = WaitDialog($pid, 60)
	If $start = "" Then
		Result("superpi_error", "no start message")
		ProcessClose($pid)
		Return
	EndIf
	LogStep("superpi", "message '" & WinGetTitle($start) & "': " & OneLine(WinGetText($start)))
	ControlClick($start, "", "Button1")
	Local $t0 = Tick()
	LogStep("begin", "superpi")
	WinWaitClose($start, "", 10)

	Local $done = WaitDialog($pid, $timeout)
	Local $t1 = Tick()
	LogStep("end", "superpi")
	If $done = "" Then
		Result("superpi_error", "timeout after " & $timeout & " s")
		ProcessClose($pid)
		Return
	EndIf
	LogStep("superpi", "message '" & WinGetTitle($done) & "': " & OneLine(WinGetText($done)))
	ControlClick($done, "", "Button1")
	Sleep(1000)
	ProcessClose($pid)

	Local $rec = StringStripWS(FileRead($dir & "\pi_rec.txt"), 3)
	FileCopy($dir & "\pi_rec.txt", $RES & "\PI_REC.TXT", 1)
	Result("superpi_digits", $digits)
	Result("superpi_ms", $t1 - $t0)
	; pi_rec.txt has one line per size: "+ 000h 01m 23s    [  1M]" or "- Not calculated."
	Local $m = StringRegExp($rec, "\+ (\d+)h (\d+)m (\d+)s\s*\[\s*" & $digits & "\]", 1)
	If @error Then
		Result("superpi_error", "no pi_rec.txt line for " & $digits)
	Else
		Result("superpi_rec_s", Number($m[0]) * 3600 + Number($m[1]) * 60 + Number($m[2]))
	EndIf
EndFunc

; Wait up to $timeout_s for a message box (#32770) of $pid; return its handle or "".
Func WaitDialog($pid, $timeout_s)
	Local $t = TimerInit()
	While TimerDiff($t) < $timeout_s * 1000
		Local $list = WinList()
		For $i = 1 To $list[0][0]
			Local $h = $list[$i][1]
			If WinGetProcess($h) = $pid And BitAND(WinGetState($h), 2) And ClassOf($h) = "#32770" Then Return $h
		Next
		If Not ProcessExists($pid) Then Return ""
		Sleep(100)
	WEnd
	Return ""
EndFunc

Func OneLine($s)
	Return StringStripWS(StringReplace(StringReplace($s, @CR, ""), @LF, " | "), 7)
EndFunc
