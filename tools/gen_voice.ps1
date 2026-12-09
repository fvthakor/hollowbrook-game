# Renders every spoken line to assets/voice/<id>.wav with Windows text-to-speech (System.Speech).
# Usage: powershell -NoProfile -File tools/gen_voice.ps1
Add-Type -AssemblyName System.Speech
$out = Join-Path (Split-Path $PSScriptRoot -Parent) 'assets\voice'
New-Item -ItemType Directory -Force $out | Out-Null

# id | voice | pitch | rate | text
$lines = @(
 @('m1_a0','Microsoft David Desktop','-12%','-1','Come on. Let us talk somewhere quieter.'),
 @('m1_a1','Microsoft David Desktop','+10%','+1','Sure. What is the job?'),
 @('m1_a2','Microsoft David Desktop','-12%','-1','I have a small delivery job.'),
 @('m1_a3','Microsoft David Desktop','+10%','+1','What kind of delivery?'),
 @('m1_a4','Microsoft David Desktop','-12%','-1','Just a package. Pick it up from the harbor and bring it to an address.'),
 @('m1_a5','Microsoft David Desktop','+10%','+1','What is inside?'),
 @('m1_a6','Microsoft David Desktop','-12%','-1','Nothing you need to worry about.'),
 @('m1_a7','Microsoft David Desktop','+10%','+1','How much?'),
 @('m1_a8','Microsoft David Desktop','-12%','-1','Five hundred dollars.'),
 @('m1_a9','Microsoft David Desktop','+10%','+1','Fine. I need the money anyway.'),
 @('m1_a10','Microsoft David Desktop','-12%','-1','Good. Let us get you a car.'),
 @('m1_b0','Microsoft David Desktop','-12%','-1','Here is your five hundred.'),
 @('m1_b1','Microsoft David Desktop','+10%','+1','You owe me an explanation.'),
 @('m1_b2','Microsoft David Desktop','-12%','-1','You got paid. That is what matters.'),
 @('m1_b3','Microsoft David Desktop','+10%','+1','Those guys were not ordinary people.'),
 @('m1_b4','Microsoft David Desktop','-12%','-1','Welcome to Neon Bay, Alex. Things are not always what they seem.'),
 @('m1_b5','Microsoft David Desktop','+10%','+1','I do not want trouble.'),
 @('m1_b6','Microsoft David Desktop','-12%','-1','Then stay out of other people business.'),
 @('m1_b8','Microsoft David Desktop','+10%','+1','Who is this?'),
 @('m1_b7','Microsoft Zira Desktop','-30%','-2','You have something that belongs to us.'),
 @('m1_b9','Microsoft Zira Desktop','-30%','-2','We will meet soon. Ask your friend what he took.'),
 @('m1_s0','Microsoft David Desktop','-12%','-1','Alex! Over here!'),
 @('m1_s1','Microsoft David Desktop','+10%','+1','Marcus! It has been a long time.'),
 @('m1_s2','Microsoft David Desktop','-12%','-1','Welcome to Neon Bay. How was the journey?'),
 @('m1_s3','Microsoft David Desktop','+10%','+1','Long. I am just glad to finally be here.'),
 @('m1_s4','Microsoft David Desktop','-12%','-1','Come on. Let us get out of here.'),
 @('m1_s5','Microsoft David Desktop','+10%','+1','First, tell me. Do you have any work for me?'),
 @('m1_s6','Microsoft David Desktop','-12%','-1','Actually, I might have something.'),
 @('m1_w0','Microsoft David Desktop','+2%','+1','You are here for the delivery?'),
 @('m1_w1','Microsoft David Desktop','+10%','+1','Yeah. Marcus sent me.'),
 @('m1_w2','Microsoft David Desktop','+2%','+1','Take that box.'),
 @('m1_w3','Microsoft David Desktop','+10%','+1','Is this the package?'),
 @('m1_w4','Microsoft David Desktop','+2%','+1','Yes. Do not open it.'),
 @('m1_w5','Microsoft David Desktop','+10%','+1','I was not planning to.'),
 @('m1_c0','Microsoft David Desktop','-12%','-1','You on your way?'),
 @('m1_c1','Microsoft David Desktop','+10%','+1','Yeah. I am heading there now.'),
 @('m1_c2','Microsoft David Desktop','-12%','-1','Look for Warehouse 12. Someone will be waiting.'),
 @('m1_c3','Microsoft David Desktop','+10%','+1','Got it.'),
 @('m1_c4','Microsoft David Desktop','-12%','-1','And Alex?'),
 @('m1_c5','Microsoft David Desktop','+10%','+1','What?'),
 @('m1_c6','Microsoft David Desktop','-12%','-1','Do not waste time. Just collect the package and leave.'),
 @('m1_c7','Microsoft David Desktop','+10%','+1','Understood.'),
 @('m1_d0','Microsoft David Desktop','+10%','+1','Marcus, what the hell is going on?'),
 @('m1_d1','Microsoft David Desktop','-12%','-1','Just get out of there!'),
 @('m1_d2','Microsoft David Desktop','+10%','+1','You said this was an easy delivery!'),
 @('m1_d3','Microsoft David Desktop','-12%','-1','I will explain everything later. Just drive!'),
 @('m1_d4','Microsoft David Desktop','+10%','+1','You better have some answers!'),
 @('m1_d5','Microsoft David Desktop','-12%','-1','Get to the address I sent you.'),
 @('m1_h0','Microsoft David Desktop','-12%','-1','You made it.'),
 @('m1_h1','Microsoft David Desktop','+10%','+1','I want some answers.'),
 @('m1_h2','Microsoft David Desktop','-12%','-1','First, let us finish the job.'),
 @('m1_h3','Microsoft David Desktop','+10%','+1','Here. Take your package.'),
 @('gang_shout','Microsoft David Desktop','-30%','+3','Hey! That is ours! Stop him! Do not let him leave!'),
 @('police_stop','Microsoft David Desktop','-5%','+2','Police! Stay where you are! Hands where I can see them!'),
 @('police_out','Microsoft David Desktop','-5%','+2','Police! Step out of the vehicle, now!'),
 @('police_arrest','Microsoft David Desktop','-5%','+2','You are under arrest! Do not move!'),
 @('police_wasted','Microsoft David Desktop','-5%','+3','Out of the car! Get on the ground, now!')
)
$synth = New-Object System.Speech.Synthesis.SpeechSynthesizer
$fmt = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(22050, [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono)
foreach ($l in $lines) {
  $id,$voice,$pitch,$rate,$text = $l
  $synth.SelectVoice($voice)
  $synth.SetOutputToWaveFile((Join-Path $out "$id.wav"), $fmt)
  $ssml = "<speak version='1.0' xmlns='http://www.w3.org/2001/10/synthesis' xml:lang='en-US'><prosody pitch='$pitch' rate='$rate'>$text</prosody></speak>"
  $synth.SpeakSsml($ssml)
  $synth.SetOutputToNull()
  Write-Host "ok $id"
}
