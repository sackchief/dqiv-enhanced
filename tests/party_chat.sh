#!/bin/sh
# Party chat (runtime/partychat.c): the New Game route into the hero's village, then the menu's
# Talk. Alone, the hero gets "You don't have any fellow party members..." (802199). Then as if
# in chapter 2 on floor 4 with Alena, Kiryl and Borya and story flag 104 (DQIV_PCTEST): the
# five lines of that floor and flag are found, and they aren't said twice; the fourth Talk in
# the same place gets silence (802267), as in the Japanese game. Last, B while walking starts it.
# Needs the party chat's lines (build/partychat, from your own main.obb): skipped without them.
set -e
cd "$(dirname "$0")/.."
[ -d build/partychat ] || { echo "party_chat: skipped (no build/partychat: build with your main.obb)"; exit 0; }
T=$(mktemp -d)
R=$(cat tests/routes/new_game.txt | tr '\n' ';')
TALK="7820:X:4;7870:UP:4;7900:A:4;8060:A:4"
DQIV_PARTYCHAT=build/partychat DQIV_PCLOG=1 DQIV_RTC=1760000000 DQIV_INPUT="$R$TALK" ./dqiv-headless build/dqiv.nds build/extract 8100 1 $T/a.sav 2> $T/a.txt
f=8150; for k in 1 2 3; do TALK="$TALK;$f:X:4;$((f+50)):UP:4;$((f+80)):A:4;$((f+240)):A:4"; f=$((f+330)); done
DQIV_PARTYCHAT=build/partychat DQIV_PCLOG=1 DQIV_PCTEST=2,4,104,4+5+6 DQIV_RTC=1760000000 DQIV_INPUT="$R$TALK" ./dqiv-headless build/dqiv.nds build/extract $f 1 $T/b.sav 2> $T/b.txt
DQIV_PARTYCHAT=build/partychat DQIV_PCLOG=1 DQIV_PCTEST=2,4,104,4+5+6 DQIV_RTC=1760000000 DQIV_INPUT="${R}7900:B:3" ./dqiv-headless build/dqiv.nds build/extract 8000 1 $T/c.sav 2> $T/c.txt
GOT=$(grep "^party chat: chapter" $T/a.txt $T/b.txt $T/c.txt | sed 's/.*-> //' | tr '\n' '|')
rm -rf $T
EXP="0 lines, says 802199 (x1)|5 lines, says 508704 (x1)|4 lines, says 508702 (x1)|3 lines, says 508708 (x1)|0 lines, says 802267 (x1)|5 lines, says 508704 (x1)|"
[ "$GOT" = "$EXP" ] && { echo "party_chat: as expected (alone, then 5, 4, 3 lines, then silence; B while walking)"; exit 0; }
echo "party_chat: DIFFERENT: $GOT"; echo "  expected $EXP"; exit 1
