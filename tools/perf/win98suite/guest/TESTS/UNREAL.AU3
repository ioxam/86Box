; unreal: Unreal 226 (Glide) built-in timedemo on the intro flyby (Unreal.unr, the
; default map). After [unreal] load_s (default 30) it opens the command line (Tab),
; types "timedemo 1 0 <cycles>" and waits for Unreal to exit by itself after that
; many flyby cycles. The first cycle starts when the flyby path next loops, so a
; run is up to two flyby lengths long.
; Results per cycle from Unreal.log "Cycle #n: <fps> FPS (<frames> frames, <s> seconds)":
; unreal_c<n>_fps, unreal_c<n>_frames, unreal_c<n>_seconds; unreal_fps is the last cycle's.
Func TestUnreal()
	Local $dir = "C:\Program Files\Unreal\System"
	Local $log = $dir & "\Unreal.log"
	Local $load = Number(JobOpt("unreal", "load_s", "30"))
	Local $cycles = Number(JobOpt("unreal", "cycles", "1"))
	Local $timeout = Number(JobOpt("unreal", "timeout_s", "900"))
	Local $re = "Cycle #(\d+): ([\d.]+) FPS \((\d+) frames, ([\d.]+) seconds\)"

	FileDelete($log)
	Local $pid = Run('"' & $dir & '\Unreal.exe"', $dir)
	If $pid = 0 Then
		Result("unreal_error", "Unreal.exe did not start")
		Return
	EndIf
	If Not WinWait("Unreal", "", 60) Then
		Result("unreal_error", "no Unreal window")
		ProcessClose($pid)
		Return
	EndIf
	LogStep("unreal", "window '" & WinGetTitle("Unreal") & "'; loading " & $load & " s")
	Sleep($load * 1000)
	WinActivate("Unreal")
	Send("{TAB}")
	Sleep(500)
	Send("timedemo 1 0 " & $cycles)
	Sleep(200)
	Send("{ENTER}")
	LogStep("begin", "unreal")

	Local $t = TimerInit()
	While ProcessExists($pid)
		If TimerDiff($t) > $timeout * 1000 Then
			Result("unreal_error", "timeout after " & $timeout & " s")
			WinActivate("Unreal")
			ProcessClose($pid)
			ExitLoop
		EndIf
		Sleep(500)
	WEnd
	LogStep("end", "unreal")
	Sleep(1000)

	Local $txt = FileRead($log)
	FileCopy($log, $RES & "\UNREAL.LOG", 1)
	Local $m = StringRegExp($txt, $re, 3)
	If @error Then
		Result("unreal_error", "no Cycle line in Unreal.log")
		Return
	EndIf
	For $i = 0 To UBound($m) - 1 Step 4
		Result("unreal_c" & $m[$i] & "_fps", $m[$i + 1])
		Result("unreal_c" & $m[$i] & "_frames", $m[$i + 2])
		Result("unreal_c" & $m[$i] & "_seconds", $m[$i + 3])
	Next
	Result("unreal_fps", $m[UBound($m) - 3])
EndFunc
