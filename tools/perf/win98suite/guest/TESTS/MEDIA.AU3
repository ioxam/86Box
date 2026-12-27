; media: playback, a fixed guest time; no score, compare the speed over its window.
;   [media] play=video,mp3  mp3_s=20  (also: midi)  midi=<file>  midi_s=40
;   video   Half-Life's sierra.avi and valve.avi in Media Player: software video
;           decoding, sound and drawing
;   mp3     Winamp's demo.mp3 on repeat for mp3_s
;   midi    a MIDI file in Media Player for midi_s: the sound card's synthesizer
Func TestMedia()
	Local $what = JobOpt("media", "play", "video,mp3")
	If StringInStr($what, "video") Then
		Local $mp = @ProgramFilesDir & "\Windows Media Player\mplayer2.exe"
		LogStep("begin", "media_video")
		Local $avi = StringSplit("sierra,valve", ",")
		For $i = 1 To $avi[0]
			Local $pid = Run('"' & $mp & '" /play /close "C:\Program Files\Sierra\Half-Life\valve\media\' & $avi[$i] & '.avi"')
			If $pid = 0 Then Result("media_error", "mplayer2.exe did not start")
			If Not ProcessWaitClose($pid, 180) Then
				Result("media_error", $avi[$i] & ".avi did not end")
				ProcessClose($pid)
			EndIf
		Next
		LogStep("end", "media_video")
	EndIf
	If StringInStr($what, "mp3") Then
		Local $wa = @ProgramFilesDir & "\Winamp"
		IniWrite($wa & "\Winamp.ini", "Winamp", "repeat", "1")
		If Not Run('"' & $wa & '\winamp.exe" "' & $wa & '\demo.mp3"', $wa) Then Result("media_error", "winamp.exe did not start")
		Sleep(5000)
		LogStep("begin", "media_mp3")
		Sleep(Number(JobOpt("media", "mp3_s", "20")) * 1000)
		LogStep("end", "media_mp3")
		ProcessClose("winamp.exe")
	EndIf
	If StringInStr($what, "midi") Then
		Local $mid = Run('"' & @ProgramFilesDir & '\Windows Media Player\mplayer2.exe" /play "' & JobOpt("media", "midi", "C:\WINDOWS\MEDIA\canyon.mid") & '"')
		Sleep(8000)
		LogStep("begin", "media_midi")
		Sleep(Number(JobOpt("media", "midi_s", "40")) * 1000)
		LogStep("end", "media_midi")
		ProcessClose($mid)
	EndIf
EndFunc
