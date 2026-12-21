; idle: sit at the desktop for [idle] seconds (default 60). For boot and
; background-load checks: what the emulator costs with Windows doing nothing.
Func TestIdle()
	Local $s = Number(JobOpt("idle", "seconds", "60"))
	LogStep("begin", "idle")
	Sleep($s * 1000)
	LogStep("end", "idle")
	Result("idle_seconds", $s)
EndFunc
