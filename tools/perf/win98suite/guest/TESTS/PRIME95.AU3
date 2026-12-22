; prime95: Prime95 24.14 Options > Benchmark (x87 FFTs on a Pentium II: an FPU test).
; Waits for results.txt to reach [prime95] last (default "67 bit trial factors"),
; or for it to stop growing for 60 s after the trial factoring lines start.
; Results: p95_fft_<size>_ms and p95_tf_<bits>_ms (Prime95's best times, which it
; takes with RDTSC), p95_fft_sum_ms, and p95_ms (guest GetTickCount, menu to done).
; [prime95] torture=N runs its torture test instead: see TorturePrime95().
Func TestPrime95()
	Local $dir = "C:\Program Files\Prime95"
	Local $file = $dir & "\results.txt"
	Local $torture = Number(JobOpt("prime95", "torture", "0"))

	If $torture > 0 Then
		TorturePrime95($dir, $file, $torture)
		Return
	EndIf
	Local $last = JobOpt("prime95", "last", "67 bit trial factors")
	Local $timeout = Number(JobOpt("prime95", "timeout_s", "1800"))

	FileDelete($file)
	Local $pid = Run('"' & $dir & '\Prime95.exe"', $dir)
	If $pid = 0 Or Not WinWait("Prime95", "", 30) Then
		Result("p95_error", "Prime95 did not start")
		Return
	EndIf
	Sleep(2000)
	If Not WinMenuSelectItem("Prime95", "", "&Options", "&Benchmark") Then
		Result("p95_error", "no Options > Benchmark menu")
		ProcessClose($pid)
		Return
	EndIf
	Local $t0 = Tick()
	LogStep("begin", "prime95")

	Local $t = TimerInit(), $size = -1, $still = 0, $txt = ""
	While 1
		If TimerDiff($t) > $timeout * 1000 Then
			Result("p95_error", "timeout after " & $timeout & " s")
			ExitLoop
		EndIf
		If Not ProcessExists($pid) Then
			Result("p95_error", "Prime95 exited")
			ExitLoop
		EndIf
		Sleep(1000)
		$txt = FileRead($file)
		If StringInStr($txt, $last) Then ExitLoop
		If StringLen($txt) = $size And StringInStr($txt, "trial factors") Then
			$still += 1
			If $still >= 60 Then
				LogStep("prime95", "results.txt unchanged for 60 s; '" & $last & "' never came")
				ExitLoop
			EndIf
		Else
			$still = 0
		EndIf
		$size = StringLen($txt)
	WEnd
	Local $t1 = Tick()
	LogStep("end", "prime95")
	ProcessClose($pid)
	FileCopy($file, $RES & "\P95RESULTS.TXT", 1)

	Local $fft = StringRegExp($txt, "Best time for (\d+K) FFT length: ([\d.]+) ms", 3)
	Local $tf = StringRegExp($txt, "Best time for (\d+) bit trial factors: ([\d.]+) ms", 3)
	If @error And Not IsArray($fft) Then
		Result("p95_error", "no timings in results.txt")
		Return
	EndIf
	Local $sum = 0
	If IsArray($fft) Then
		For $i = 0 To UBound($fft) - 1 Step 2
			Result("p95_fft_" & $fft[$i] & "_ms", $fft[$i + 1])
			$sum += Number($fft[$i + 1])
		Next
		Result("p95_fft_sum_ms", Round($sum, 3))
	EndIf
	If IsArray($tf) Then
		For $i = 0 To UBound($tf) - 1 Step 2
			Result("p95_tf_" & $tf[$i] & "_ms", $tf[$i + 1])
		Next
	EndIf
	Result("p95_ms", $t1 - $t0)
EndFunc

; Prime95's own x87 check (Prime95.exe -T): Lucas-Lehmer iterations with known
; results, whose rounding errors it also tests, until N FFT lengths have passed or
; one has failed. It stays on each length for about 15 minutes, 1024K first.
; Results: p95_selftest_passed (FFT lengths passed), p95_selftest = ok or failed;
; P95TORTR.TXT is its results.txt.
Func TorturePrime95($dir, $file, $n)
	Local $timeout = Number(JobOpt("prime95", "timeout_s", "3600"))
	Local $ini = FileRead($dir & "\prime.txt")

	$ini = StringRegExpReplace($ini, "(?im)^(MinTortureFFT|MaxTortureFFT|TortureMem|TortureTime|StressTester)=.*(\r\n|\z)", "")
	If $ini <> "" And StringRight($ini, 2) <> @CRLF Then $ini &= @CRLF
	FileDelete($dir & "\prime.txt")
	FileWrite($dir & "\prime.txt", "StressTester=1" & @CRLF & "MinTortureFFT=8" & @CRLF & "MaxTortureFFT=1024" & @CRLF & "TortureMem=8" & @CRLF & $ini)
	FileDelete($file)
	Local $pid = Run('"' & $dir & '\Prime95.exe" -T', $dir)
	If $pid = 0 Or Not WinWait("Prime95", "", 30) Then
		Result("p95_error", "Prime95 did not start")
		Return
	EndIf
	LogStep("begin", "prime95_selftest")

	Local $t = TimerInit(), $txt = "", $passed = 0, $state = "timeout"
	While TimerDiff($t) < $timeout * 1000
		Sleep(1000)
		$txt = FileRead($file)
		StringReplace($txt, "passed", "passed")
		$passed = @extended
		If StringInStr($txt, "FATAL") Or StringInStr($txt, "failure") Then
			$state = "failed"
			ExitLoop
		EndIf
		If $passed >= $n Then
			$state = "ok"
			ExitLoop
		EndIf
		If Not ProcessExists($pid) Then
			$state = "exited"
			ExitLoop
		EndIf
	WEnd
	LogStep("end", "prime95_selftest")
	ProcessClose($pid)
	FileCopy($file, $RES & "\P95TORTR.TXT", 1)
	Result("p95_selftest", $state)
	Result("p95_selftest_passed", $passed)
	If $state <> "ok" Then Result("p95_error", "self-test " & $state)
EndFunc
