; q3: Quake III Arena 1.32 timedemo.
;   [q3] demo=four  timeout_s=900  args=<extra +set ... before +demo>
; Runs quake3.exe +set logfile 2 +set timedemo 1 +set nextdemo quit +demo <demo>.
; logfile 2 writes baseq3\qconsole.log unbuffered; the score is its line
; "<frames> frames, <seconds> seconds: <fps> fps". If Quake III doesn't quit by
; itself after that line, it is closed 5 s later.
Func TestQ3()
	Local $dir = "C:\Program Files\Quake III Arena"
	Local $log = $dir & "\baseq3\qconsole.log"
	Local $demo = JobOpt("q3", "demo", "four")
	Local $timeout = Number(JobOpt("q3", "timeout_s", "900"))
	Local $extra = JobOpt("q3", "args", "")
	Local $re = "(\d+) frames,\s*([\d.]+) seconds:\s*([\d.]+) fps"

	FileDelete($log)
	FileCopy($dir & "\baseq3\q3config.cfg", $RES & "\Q3CONFIG.CFG", 1)
	Local $cmd = '"' & $dir & '\quake3.exe" +set logfile 2 +set timedemo 1 +set nextdemo quit ' & $extra & ' +demo ' & $demo
	LogStep("q3", "run " & $cmd)
	Local $pid = Run($cmd, $dir)
	If $pid = 0 Then
		Result("q3_error", "quake3.exe did not start")
		Return
	EndIf
	LogStep("begin", "q3")

	Local $t = TimerInit(), $scored = 0
	While ProcessExists($pid)
		If TimerDiff($t) > $timeout * 1000 Then
			LogStep("q3", "timeout after " & $timeout & " s")
			Result("q3_error", "timeout")
			ProcessClose($pid)
			ExitLoop
		EndIf
		If $scored = 0 And StringRegExp(FileRead($log), $re, 0) Then
			$scored = TimerInit()
			LogStep("end", "q3")
		EndIf
		If $scored <> 0 And TimerDiff($scored) > 5000 Then
			LogStep("q3", "still running 5 s after the score: closing it")
			ProcessClose($pid)
			ExitLoop
		EndIf
		Sleep(250)
	WEnd
	If $scored = 0 Then LogStep("end", "q3")
	LogStep("q3", "exited")

	Local $txt = FileRead($log)
	FileCopy($log, $RES & "\Q3CONSOLE.LOG", 1)
	Local $m = StringRegExp($txt, $re, 1)
	If @error Then
		Result("q3_error", "no fps line in qconsole.log")
	Else
		Result("q3_demo", $demo)
		Result("q3_frames", $m[0])
		Result("q3_seconds", $m[1])
		Result("q3_fps", $m[2])
	EndIf
EndFunc
