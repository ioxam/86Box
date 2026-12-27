; halflife: Half-Life 1.1.0.8 timedemo with the software renderer (3D drawn by the
; CPU; q3 and unreal draw through the Voodoo3).
;   [halflife] demo=hlbench  size=640x480  timeout_s=900  args=<extra>
; The demo is guest/ASSETS/HLBENCH.DEM (your own recording, not in git, see the
; README), put in valve\ by the host. The score is the
; console's line "<frames> frames <seconds> seconds <fps> fps" in qconsole.log.
; To make the demo: record=<map>, record_frames=<frames, default 1000>;
; valve\HLBENCH.DEM then comes back in RESULTS.
Func TestHalfLife()
	Local $dir = "C:\Program Files\Sierra\Half-Life"
	Local $log = $dir & "\valve\qconsole.log"
	Local $demo = JobOpt("halflife", "demo", "hlbench")
	Local $size = StringSplit(JobOpt("halflife", "size", "640x480"), "x")
	Local $timeout = Number(JobOpt("halflife", "timeout_s", "900"))
	Local $record = JobOpt("halflife", "record", "")
	Local $re = "(\d+) frames\s+([\d.]+) seconds\s+([\d.]+) fps"

	FileDelete($log)
	; Keys sent to the game don't reach it, so autoexec.cfg does all: waits (one frame
	; each) for the map to load and the ride to pass, or for the timedemo to end; then
	; the game quits. Killed instead, it sometimes leaves its sound playing (about one
	; run in eight) and the next program that opens the sound card hangs.
	; Without a +map the game stops at its menu; the file's own commands go first.
	Local $cfg = 'alias w10 "wait;wait;wait;wait;wait;wait;wait;wait;wait;wait"' & @CRLF & _
			'alias w100 "w10;w10;w10;w10;w10;w10;w10;w10;w10;w10"' & @CRLF
	If $record <> "" Then
		$cfg &= 'map ' & $record & @CRLF & 'w100;w100' & @CRLF & 'record ' & $demo & @CRLF
		For $i = 1 To Number(JobOpt("halflife", "record_frames", "1000")) / 100
			$cfg &= 'w100' & @CRLF
		Next
		$cfg &= 'stop' & @CRLF & 'w10' & @CRLF & 'quit' & @CRLF
	Else
		$cfg &= 'developer 1' & @CRLF & 'timedemo ' & $demo & @CRLF
		For $i = 1 To Number(JobOpt("halflife", "wait_frames", "1500")) / 100
			$cfg &= 'w100' & @CRLF
		Next
		$cfg &= 'quit' & @CRLF
	EndIf
	FileDelete($dir & "\valve\autoexec.cfg")
	FileWrite($dir & "\valve\autoexec.cfg", $cfg)
	Local $cmd = '"' & $dir & '\hl.exe" -soft -console -condebug -w ' & $size[1] & ' -h ' & $size[2] & ' ' & JobOpt("halflife", "args", "") & ' +map ' & JobOpt("halflife", "map", "c0a0")
	LogStep("halflife", "run " & $cmd)
	Local $pid = Run($cmd, $dir)
	If $pid = 0 Then
		Result("halflife_error", "hl.exe did not start")
		Return
	EndIf

	If $record <> "" Then
		If Not ProcessWaitClose("hl.exe", $timeout) Then ProcessClose("hl.exe")
		LogStep("halflife", "recorded")
		FileCopy($log, $RES & "\HLCONSOL.LOG", 1)
		FileCopy($dir & "\valve\" & $demo & ".dem", $RES & "\HLBENCH.DEM", 1)
		Return
	EndIf

	LogStep("begin", "halflife")
	Local $t = TimerInit(), $scored = False
	While ProcessExists("hl.exe") And Not $scored
		If TimerDiff($t) > $timeout * 1000 Then
			Result("halflife_error", "timeout")
			ExitLoop
		EndIf
		$scored = StringRegExp(FileRead($log), $re, 0)
		Sleep(250)
	WEnd
	LogStep("end", "halflife")
	If Not ProcessWaitClose("hl.exe", 60) Then
		LogStep("halflife", "did not quit, killed")
		ProcessClose("hl.exe")
	EndIf
	FileCopy($log, $RES & "\HLCONSOL.LOG", 1)
	Local $m = StringRegExp(FileRead($log), $re, 1)
	If @error Then
		Result("halflife_error", "no fps line in qconsole.log")
	Else
		Result("halflife_frames", $m[0])
		Result("halflife_seconds", $m[1])
		Result("halflife_fps", $m[2])
	EndIf
EndFunc
