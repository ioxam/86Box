; 7zip: 7-Zip 9.20's own benchmark (LZMA: integer, branches, memory), one thread.
;   [7zip] passes=1  dict=20 (2^20 bytes, the largest dictionary tried)  timeout_s=1800
; Scores from its Avr and Tot lines, in RESULTS\7ZIP.TXT (scores.py): MIPS.
Func Test7Zip()
	Local $bat = $BENCH & "\ZIP7.BAT", $out = $RES & "\7ZIP.TXT"
	FileDelete($bat)
	FileWrite($bat, "@echo off" & @CRLF & "cd \PROGRA~1\7-ZIP" & @CRLF & "7z.exe b " & JobOpt("7zip", "passes", "1") & _
			" -mmt1 -md" & JobOpt("7zip", "dict", "20") & " > " & $out & @CRLF & "echo done > " & $RES & "\7ZIP.END" & @CRLF)
	LogStep("begin", "7zip")
	Local $pid = Run(@ComSpec & " /c " & $bat, $BENCH, @SW_MINIMIZE)
	Local $t = TimerInit(), $timeout = Number(JobOpt("7zip", "timeout_s", "1800")) * 1000
	While Not FileExists($RES & "\7ZIP.END") And TimerDiff($t) < $timeout
		Sleep(250)
	WEnd
	LogStep("end", "7zip")
	If $pid = 0 Or Not FileExists($RES & "\7ZIP.END") Then Result("7zip_error", "did not finish")
	ProcessClose("7z.exe")
EndFunc
