#!/usr/bin/env bash
# Makes the test sounds: plain computer tones, in every format the ffmpeg command can write.
# No music is stored in this repo.   tests/make_fixtures.sh <folder>
set -euo pipefail
D="${1:?folder}"; mkdir -p "$D"; cd "$D"
[ -f .done ] && exit 0
F() { ffmpeg -nostdin -hide_banner -loglevel error -y "$@"; }
SRC="aevalsrc=0.5*sin(2*PI*(200*t+300*t*t))|0.4*sin(2*PI*1000*t+0.3):s=44100:d=3"
F -f lavfi -i "$SRC" -c:a pcm_s16le -bitexact ref.wav
F -f lavfi -i "${SRC/44100/96000}" -c:a pcm_s24le -bitexact ref96.wav
META=(-metadata title="Tëst tone" -metadata artist="Bench" -metadata album="Tones" -metadata album_artist="Many"
      -metadata track=3/12 -metadata date=2026 -metadata genre=Test -metadata composer="Nobody"
      -metadata REPLAYGAIN_TRACK_GAIN="-6.50 dB" -metadata REPLAYGAIN_TRACK_PEAK="0.900000")
c() { local o="$1"; shift; F -i ref.wav "${META[@]}" "$@" "$o"; }
c t.flac -c:a flac; c t.m4a -c:a alac; mv t.m4a alac.m4a; c t.wv -c:a wavpack; c t.tta -c:a tta
c t.aiff -c:a pcm_s16be -write_id3v2 1; c t.caf -c:a pcm_s16be; c t.w64 -c:a pcm_s16le; c t.au -c:a pcm_s16be
c t.mka -c:a flac
c cbr.mp3 -c:a libmp3lame -b:a 192k; c vbr.mp3 -c:a libmp3lame -q:a 2; c t.ogg -c:a libvorbis -q:a 6
c t.opus -c:a libopus -b:a 160k; c aac.m4a -c:a aac -b:a 192k; c t.aac -c:a aac -b:a 192k
c t.wma -c:a wmav2 -b:a 192k; c t.webm -c:a libopus -b:a 160k; c t.ac3 -c:a ac3 -b:a 320k; c t.mp2 -c:a mp2 -b:a 256k
F -i ref96.wav -c:a flac -sample_fmt s32 -bits_per_raw_sample 24 hi.flac
F -i ref.wav -c:a pcm_f32le f32.wav; F -i ref.wav -c:a pcm_u8 u8.wav; F -i ref.wav -c:a pcm_s32le s32.wav
F -i ref.wav -ac 1 -c:a flac mono.flac
F -f lavfi -i "aevalsrc=0.2|0|0|0|0|0:c=5.1:s=48000:d=1" -c:a flac fl51.flac
F -f lavfi -i "sine=440:r=384000:d=1" -ac 2 -c:a pcm_s32le hi384.wav
# One tone cut in two at a spot that is not a whole period: gapless must hide the cut.
F -f lavfi -i "aevalsrc=0.5*sin(2*PI*441*t)|0.5*sin(2*PI*441*t):s=44100:d=4" -c:a pcm_s16le -bitexact whole.wav
F -i whole.wav -af atrim=end_sample=77777 -c:a flac a.flac; F -i whole.wav -af atrim=start_sample=77777,asetpts=N/SR/TB -c:a flac b.flac
F -i whole.wav -af atrim=end_sample=77777 -c:a libmp3lame -b:a 256k a.mp3
F -i whole.wav -af atrim=start_sample=77777,asetpts=N/SR/TB -c:a libmp3lame -b:a 256k b.mp3
F -f lavfi -i "color=red:s=64x64:d=1" -frames:v 1 cover.png
F -f lavfi -i "aevalsrc=0.25|0.25:s=44100:d=3" -c:a flac dc1.flac; F -f lavfi -i "aevalsrc=-0.25|-0.25:s=48000:d=3" -c:a flac dc2.flac
F -f lavfi -i "aevalsrc=0.5|0.5:s=44100:d=3" -c:a flac dc3.flac
cp ref.wav "sp ace ünï.wav"; head -c 3000 cbr.mp3 > broken.mp3; seq 1 20000 | gzip -n > noise.mp3; : > empty.flac; echo hello > text.wav
touch .done
