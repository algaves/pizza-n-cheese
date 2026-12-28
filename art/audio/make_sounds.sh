#!/bin/sh
# Makes every file of assets/sounds/ from nothing, and checks it as the game
# will decode it (docs/plans/audio.md).
#
#   art/audio/make_sounds.sh
#
# Needs gcc, ffmpeg with libvorbis, and SDL_mixer's sources, whose
# stb_vorbis.h is the game's own decoder: they are in any configured build
# directory, or say where the header is with STB_VORBIS=<file>. It works in
# build-sounds/, which git ignores: the WAV files, report.txt with every
# measure, and demo.wav, a drive to listen to. If a check fails it says which,
# leaves assets/sounds/ as it was, and returns 1.
set -u
here=$(cd "$(dirname "$0")" && pwd) || exit 1
root=$(cd "$here/../.." && pwd) || exit 1
work=$root/build-sounds
quality=1 # of the loops
bad=0

if [ -z "${STB_VORBIS:-}" ]; then
    for STB_VORBIS in "$root"/build*/_deps/sdl3_mixer-src/src/stb_vorbis/stb_vorbis.h; do
        [ -f "$STB_VORBIS" ] && break
    done
fi
[ -f "$STB_VORBIS" ] || {
    echo "No stb_vorbis.h: configure a build first, or set STB_VORBIS" >&2
    exit 1
}
mkdir -p "$work/tmp" && cd "$work" || exit 1
TMPDIR=$work/tmp # the compiler's
export TMPDIR
: > report.txt

# Another compiler may ask for the random numbers in another order: the sounds
# are then as good, but not the same files.
for program in engine tyres crash water horn siren start delivery; do
    ${CC:-gcc} -std=gnu11 -O2 -Wall -Wextra -ffp-contract=off \
        "$here/$program.c" -o "$program" -lm || exit 1
done
for program in check demo; do # -w: the warnings would be stb_vorbis's
    ${CC:-gcc} -std=gnu11 -O2 -w -ffp-contract=off \
        -I "$(dirname "$STB_VORBIS")" "$here/$program.c" -o "$program" -lm ||
        exit 1
done

# encode <name> <quality>: without dates or random numbers in the file
encode() {
    ffmpeg -nostdin -v error -y -i "$1.wav" -c:a libvorbis -q:a "$2" \
        -map_metadata -1 -fflags +bitexact -flags:a +bitexact "$1.ogg" ||
        exit 1
}

# must <command>: notes the check, and that it failed
must() {
    "$@" >> report.txt || {
        echo "Failed: $*" >&2
        bad=1
    }
}

# The coding leaves a small step where a loop joins, another for each start of
# the loop: this tries some, and keeps the one that shows least.
#   find_start <name> <kind of check> <rpm, notes or nothing> <generator>
find_start() {
    name=$1 kind=$2 rpm=$3
    shift 3
    best=9 start=0
    for TURN in 0 1 2 3 5 7 9 11 last; do
        [ "$TURN" = last ] && TURN=$start
        export TURN
        "$@" > made.txt || exit 1
        encode "$name" "$quality"
        now=$(./check "$kind" "$name.ogg" $rpm |
            awk '/^  seam/ { print $7; exit }')
        if awk "BEGIN { exit !($now < $best) }"; then
            best=$now start=$TURN
        fi
        awk "BEGIN { exit !($best <= 0.5) }" && break
    done
    unset TURN
    cat made.txt >> report.txt
    must ./check "$kind" "$name.ogg" $rpm
    must ./check codec "$name.wav" "$name.ogg"
}

# engine <name> <family> <rpm> <load> <seconds>
engine() {
    find_start "$1" engine "$3" ./engine "$1.wav" "$2" "$3" "$4" "$5"
}

# loop <name> <sound> <seconds> <kind of check> [step: A, B or C]
loop() {
    find_start "$1" "$4" "" ./tyres "$1.wav" "$2" "$3" "${5:-B}"
}

# shot <name> <sound> <variants> [program] [kind of check]
shot() {
    v=1
    while [ "$v" -le "$3" ]; do
        "./${4:-crash}" "$1_$v.wav" "$2" "$v" >> report.txt || exit 1
        encode "$1_$v" 2
        must ./check "${5:-shot}" "$1_$v.ogg"
        [ "$v" -gt 1 ] && must ./check pair "$1_$((v - 1)).ogg" "$1_$v.ogg"
        [ "$v" -gt 2 ] && must ./check pair "$1_1.ogg" "$1_$v.ogg"
        v=$((v + 1))
    done
}

# once <name> <quality> <kind of check> <generator, and what follows the file>
once() {
    name=$1 finer=$2 kind=$3 program=$4
    shift 4
    "./$program" "$name.wav" "$@" >> report.txt || exit 1
    encode "$name" "$finer"
    must ./check "$kind" "$name.ogg"
}

engine engine_van_idle van 850 0.1 3.4
engine engine_van_low van 1250 1 2
engine engine_van_mid van 1850 1 2
engine engine_van_high van 2700 1 2
engine engine_van_top van 3900 1 2
engine engine_van_off_low van 1900 0 2
engine engine_van_off_high van 3600 0 2
engine engine_car car 1800 0.6 2.1
engine engine_diesel diesel 1500 0.6 2.1
loop engine_rattle rattle 1.7 rattle
loop tyre_roll roll 2.5 grain
loop tyre_squeal squeal 2.5 squeal
for ground in gravel dirt; do # from darker to brighter
    loop "tyre_${ground}_1" $ground 2.3 grain A
    loop "tyre_${ground}_2" $ground 2.3 grain B
    loop "tyre_${ground}_3" $ground 2.3 grain C
done
loop tyre_soft soft 2.4 grain
loop tyre_splash splash 2.6 grain
loop scrape scrape 2.0 grain
shot crash_light light 3
shot crash_medium medium 3
shot crash_heavy heavy 2
shot thud_wall wall 2
shot thud_tree tree 2
shot knock_prop prop 2
shot glass glass 2
shot fall_ground land 2
shot fall_sand sand 2
shot fall_water_light light 2 water
shot fall_water_heavy heavy 3 water fall
find_start wake grain "" ./water wake.wav wake 3
find_start sink_bubbles grain "" ./water sink_bubbles.wav bubbles 2.6
find_start horn_van_1 horn "392 494" ./horn horn_van_1.wav van_a 1.2
find_start horn_van_2 horn "554 659" ./horn horn_van_2.wav van_b 1.2
find_start horn_van_3 horn "294 370" ./horn horn_van_3.wav van_c 1.2
find_start horn_car horn "420 500" ./horn horn_car.wav car 1.2
find_start horn_diesel horn "277 330" ./horn horn_diesel.wav diesel 1.2
find_start horn_boat horn "165 208" ./horn horn_boat.wav boat 1.2
find_start horn_fire horn "208 311" ./horn horn_fire.wav fire 1.2
for van in a b c d; do # delivery_a to delivery_d
    once "engine_start_$van" 0 fall start start "$van"
    once "engine_stop_$van" 0 shot start stop "$van"
done
once pizza_load 2 chime delivery load 1
shot pizza_deliver deliver 2 delivery
shot pizza_lost lost 2 delivery
once pizza_lost_sea 1 shot delivery lost_sea 1
once pizza_late 2 chime delivery late 1
once door_open 2 shot delivery open 1
once door_close 2 shot delivery close 1
once doorbell 2 chime delivery door_bell 1
once hand_bell 2 chime delivery hand_bell 1
once pizza_toss 2 shot delivery toss 1
quality=0 # long and played low, or plain notes
find_start sea_open water "" ./water sea_open.wav sea 8.7
find_start sea_shore water "" ./water sea_shore.wav shore 11.3
find_start siren_police siren "560 1120" ./siren siren_police.wav police 4
find_start siren_ambulance siren "466 622" ./siren siren_ambulance.wav ambulance 2
find_start siren_fire siren "230 440" ./siren siren_fire.wav fire 5

./demo . demo.wav || exit 1
echo "$(ls ./*.ogg | wc -l) files, $(cat ./*.ogg | wc -c) bytes," \
    "$(grep -c MISS report.txt) checks failed"
[ "$(cat ./*.ogg | wc -c)" -le 1150000 ] || {
    echo "Over 1150 kB: the web page loads them all at its start" >&2
    bad=1
}
[ "$bad" = 0 ] || exit 1
mkdir -p "$root/assets/sounds" && cp ./*.ogg "$root/assets/sounds/"
