# voicesynth.ps1 -List strings.tsv -OutDir dir -Voice "Microsoft Zira Desktop"
# One WAV per line ("ID<TAB>TEXT"), 22050 Hz 16-bit mono, by Windows' own
# speech engine (System.Speech, SAPI). VOICE_PAUSE is skipped (Rockbox ships it).
param([string]$List, [string]$OutDir, [string]$Voice = "Microsoft Zira Desktop")
Add-Type -AssemblyName System.Speech
$s = New-Object System.Speech.Synthesis.SpeechSynthesizer
$s.SelectVoice($Voice)
$fmt = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(22050, [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono)
$n = 0
foreach ($line in [System.IO.File]::ReadAllLines($List, [System.Text.Encoding]::UTF8)) {
    $tab = $line.IndexOf("`t")
    if ($tab -lt 1) { continue }
    $id = $line.Substring(0, $tab); $text = $line.Substring($tab + 1)
    if ($id -eq "VOICE_PAUSE" -or $text -eq " ") { continue }
    $s.SetOutputToWaveFile((Join-Path $OutDir "$id.wav"), $fmt)
    $s.Speak($text)
    $n++
}
$s.SetOutputToNull()
$s.Dispose()
"synthesized $n clips"
