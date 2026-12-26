# Party chat: how it works

What was found in the European ROM (YIVP), and what `runtime/partychat.c` does with it.

## What the European game still has

- **The Talk command.** The field menu's Talk, with no one in front of you, opens the party chat menu (`TownMenu_PARTY_TALK`), as in the Japanese game. Its setup (main `02037728`) asks `cmn::PartyTalk::setPartyTalkMessage` (main `02037520`) for a line, then shows it in the game's message window. It names a random companion for `{ACTOR}`, adds a member's extra lines and handles yes/no questions.
- **`setPartyTalkMessage`** still works out the floor (the map's number in the floor table, or 0x220 / 0x221 for the world map) and how many members walk outside the wagon. Then it always answers message 802290 ("There's no one there.").
- **The context.** The game still records in the same `PartyTalk` object (main `020ef9d4`, 0x1CC bytes):
  - the messages of the last people you spoke to (`setPreMessageNo`);
  - who they were (`setObjectNo`);
  - the exit you came through (`setExitNo`);
  - certain items you picked up (`setPreItem`).
  
  It clears these when you walk (`resetPartyTalk`).
- **The tables.** `data/PARAM/param_player_talk1.dat` to `param_player_talk6.dat` are on the card. They are byte for byte the same as the Android version's: one per chapter 1 to 4, one for chapters 5 and 6, and one for chapter 6 only.
- **The Japanese lines.** They are on the card (`data/MESS/ja/b0500000.mpt` to `b0552000.mpt`). The European languages have none.

## What was missing, and what the runtime adds

1. **Choosing the line.** `wrap_party_talk_message` (wrap.txt) runs the game's function first, then chooses again from the tables the way the Japanese game does.
   - It reads the records of the current floor for the chapter, by priority (0 first).
   - A record counts when all of these hold:
     - its start story flag is set and its end flag isn't;
     - its time of day matches (morning counts as night, evening as day);
     - its person matches the one last spoken to, and so does their message;
     - up to three conditions hold (story flags of the three sets, items, the leader, the hero's sex, the last exit, the Staff of Transform, the last item picked up);
     - the member who says it is walking with you and awake;
     - each member's required state holds (walking, in the wagon, alive or dead).
   - All records of the first priority that has any are candidates, and the game's own random number picks one.
   - A line said lately (the last 20) isn't said again.
   - After three lines in one place without walking, the party falls silent. With nothing to say you hear the dog (Fido), the horse (Mary Lou) or silence.
   - Alone, you hear 802199 ("You don't have any fellow party members to talk to at the moment.").
2. **The English lines.** `tools/extract_partychat.py` copies `assets/msg/en/b05*.mpt` (46 files, the DS message format) from the player's `main.obb` into `data/partychat/`.
   - At start `partychat_init` puts them after the end of the ROM, in memory only.
   - `wrap_fs_open_file` (FS_OpenFile, main `020610e4`) opens the Japanese file of the same name when the game asks for `data/MESS/<lang>/b05NNNNN.mpt`, then points the file at the English data.

## B while walking about

`wrap_field_control` (window::NormalControl::execute, main `02029b5c`, the control that takes Y for the map and X for the menu) asks for the party chat phase (0x100) when B is pressed. That is the phase the Talk command uses.

It only does so when the game would take a button itself: no part changing, no battle starting, the player not locked, no message open, the phase allowed, the fade done. It also checks that the same control ran on the frame before, so the B that closes a menu doesn't start a chat.

## Voice blips

The party chat menu leaves the message window's voice on "automatic" (0x39). `ui_MsgAddId` (main `02056194`) turns automatic into a voice from the speaker's name, but it knows only a few names (Torneko, Meena and Maya's other spellings), so everyone else is silent. The voice a line asks for (`@c1@` to `@c3@`) is read and not used.

`wrap_msg_add` gives a party chat line on automatic its own voice for that one line, by setting the next entry of the voice queue (main `0210b3d4`, its position at `0210b37c`) and setting it back afterwards. scbroede's patcher does the same thing in the USA ROM's code.

## Text fixes

`tools/extract_partychat.py` puts the mobile text right for the DS, following scbroede's list (github.com/scbroede/dq4-partychat-patcher). It changes:

- the dash and quote marks;
- `\r` line breaks to `\n`;
- the voice code `@c0@` to `@c1@`/`@c2@`/`@c3@` by speaker;
- five lines that lost their speaker's name, and Hoffman to Hank Hoffman.

The index offsets and lengths are written again.

## Record format (44 bytes, after a 4-byte header)

| Offset | Size | |
|---|---|---|
| 0 | 4 | message of the person last spoken to (0: any) |
| 4 | 4 × 3 | values of conditions 1-3 |
| 16 | 4 | first message of the line |
| 20 | 2 | start story flag (set: the line can be said) |
| 22 | 2 | end story flag (set: no longer; 0xFFFF: never ends) |
| 24 | 2 | floor |
| 26 | 2 | "document": the number of messages; 11-999 a question (messages, yes, no); 1000+ a member who adds more |
| 28 | 1 × 2 | the person last spoken to (0xFF: anyone) |
| 30 | 1 × 3 | conditions 1-3 (1/2 story flag set/clear, 3/4 and 5/6 the other two flag sets, 7/8 item, 9 leader, 10/11 hero male/female, 12 last exit, 13/14 day counters (g_CommonCounterInfo +8, entries 2 and 3: 5 minus the counter), 15-17 Staff of Transform, 18 last item) |
| 33 | 1 | the member who says it |
| 34 | 1 | bits 0-2 time of day; bits 3-5 the hero's state |
| 35-39 | 1 × 5 | the members' required states, 3 bits each |
| 40 | 1 | bits 3-6 priority |

## Addresses

They are all in `games/dqiv/eur/addrs.txt` and `wrap.txt`, each found in the code:
- The party functions and offsets are the ones the party chat menu's setup uses.
- The flag sets come from the script's flag command (type 0, 1, 2).
- Time of day is `StageStatus::getTimeZone` (+0xB4).
- The item check is the one the chapter titles use.

## Testing

`tests/party_chat.sh` takes the New Game route into the village and chooses Talk:
- Alone, it checks for 802199.
- With `DQIV_PCTEST=2,4,104,4+5+6` (as if in chapter 2 on floor 4, with story flag 104 and Alena, Kiryl and Borya in the party), it checks for 5, 4 and 3 lines, then silence.

`DQIV_PCLOG=1` logs each choice. `DQIV_PCFORCE=<message>` shows one message.

Not done yet:

- a real playthrough.
