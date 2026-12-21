; prime95: Prime95 24.14 Options > Benchmark (x87 FFTs on a Pentium II: an FPU test).
; Waits for results.txt to reach [prime95] last (default "67 bit trial factors"),
; or for it to stop growing for 60 s after the trial factoring lines start.
; Results: p95_fft_<size>_ms and p95_tf_<bits>_ms (Prime95's best times, which it
; takes with RDTSC), p95_fft_sum_ms, and p95_ms (guest GetTickCount, menu to done).
Func TestPrime95()
	Local $dir = "C:\Program Files\Prime95"
	Local $file = $dir & "\results.txt"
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
