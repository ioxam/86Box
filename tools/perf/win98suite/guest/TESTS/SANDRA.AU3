; sandra: SiSoft Sandra 2001 Pro in batch mode ("sandra /r <script>"): the modules in
; [sandra] modules (default "CPUBench,CPUMMBench,MemBench"; also VideoBench,
; DriveBench, CDROMBench) write one text report, then Sandra exits.
; Results: every "name : number unit" line of the report's benchmark modules, as
; sandra_<module>_<name>; sandra_ms (guest GetTickCount for the whole report);
; SANDRA.TXT.
Func TestSandra()
	Local $dir = "C:\Program Files\SiSoftware\SiSoft Sandra 2001 Professional"
	Local $modules = StringSplit(JobOpt("sandra", "modules", "CPUBench,CPUMMBench,MemBench"), ",")
	Local $timeout = Number(JobOpt("sandra", "timeout_s", "1800"))
	Local $script = $BENCH & "\SANDRA.INI"
	Local $report = $BENCH & "\SANDRA.TXT"

	FileDelete($report)
	FileDelete($script)
	IniWrite($script, "General", "Program Version", "600")
	IniWrite($script, "General", "Report Type", "save")
	IniWrite($script, "General", "Report File", $report)
	IniWrite($script, "General", "Append", "0")
	IniWrite($script, "General", "External Line Size", "200")
	IniWrite($script, "General", "Report File Type", "Normal")
	IniWrite($script, "General", "Encrypt", "0")
	IniWrite($script, "General", "Compress", "0")
	IniWrite($script, "General", "Comments", "86Box bench")
	IniWrite($script, "General", "Progress Dialog", "0")
	IniWrite($script, "General", "Exit After Done", "1")
	For $i = 1 To $modules[0]
		IniWrite($script, "Modules", StringStripWS($modules[$i], 3), "1")
	Next

	Local $pid = Run('"' & $dir & '\sandra.exe" /r "' & $script & '"', $dir)
	If $pid = 0 Then
		Result("sandra_error", "sandra.exe did not start")
		Return
	EndIf
	Local $t0 = Tick()
	LogStep("begin", "sandra")
	Local $t = TimerInit(), $seen = ""
	While ProcessExists($pid)
		If TimerDiff($t) > $timeout * 1000 Then
			Result("sandra_error", "timeout after " & $timeout & " s")
			ProcessClose($pid)
			ExitLoop
		EndIf
		; Log any window Sandra opens (a dialog would stop a batch run).
		Local $list = WinList()
		For $i = 1 To $list[0][0]
			Local $h = $list[$i][1]
			If WinGetProcess($h) <> $pid Or Not BitAND(WinGetState($h), 2) Then ContinueLoop
			If StringInStr($seen, "[" & $list[$i][0] & "]") Then ContinueLoop
			$seen &= "[" & $list[$i][0] & "]"
			LogStep("sandra", "window '" & $list[$i][0] & "' class=" & ClassOf($h) & ": " & OneLine(WinGetText($h)))
		Next
		Sleep(1000)
	WEnd
	LogStep("end", "sandra")
	Result("sandra_ms", Tick() - $t0)

	Local $txt = FileRead($report)
	If $txt = "" Then
		Result("sandra_error", "no report")
		Return
	EndIf
	FileCopy($report, $RES & "\SANDRA.TXT", 1)
EndFunc
