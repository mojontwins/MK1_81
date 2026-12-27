# Scripting

A script says what happens in your game: who talks, what opens what, how it is won. It is compiled by [MSC4](https://github.com/mojontwins/msc4), the script compiler of MK1, with a target for the ZX81. If you have made scripts for MK1 v3.2, you know it already: see [Differences with MK1](#differences-with-mk1).

[Churrera '81](churrera81.md#script) has an editor for scripts, which knows all that is here. `games/lamp` is a complete game made this way. Its script is a good place to start.

## Turning it on

1. In `dev/config.h`, remove the `//` before `#define ACTIVATE_SCRIPTING`.
2. Write your script in `script/script.spt`. The build compiles it each time.

| Setting | |
|---|---|
| `MAX_FLAGS` | How many variables there are, a byte each |
| `BUTTON_SCRIPT` | Key which runs `PRESS FIRE`. `sp_DOWN` is A and 6 |
| `TEXT_BOX_Y` | Row of the screen where text boxes start |

With a script, `WIN GAME` wins. If you also define `PLAYER_NUM_OBJETOS` or `SCR_FIN`, those win too.

## How it looks

    # The wizard is in room 3, at tile 4, 10
    PRESS FIRE AT SCREEN 3
        IF PLAYER TOUCHES 4, 10
        IF $1 = 9
        THEN
            TEXT BOX "MY LAMP! THANK YOU."
            WIN GAME
        END

        IF PLAYER TOUCHES 4, 10
        THEN
            TEXT BOX "BRING ME MY LAMP."
        END
    END

A script has sections. A section has clauses: conditions, `THEN`, commands and `END`. The commands run if **all** the conditions are true. Then it goes on to the next clause, unless there is a `BREAK`.

`$1` is flag 1, a variable from 0 to 255. All are 0 when a game starts. You can give them names, with `ALIAS %CARRYING = 1` at the top, and write `%CARRYING`.

## Sections

| Section | When |
|---|---|
| `ENTERING GAME` | A game starts, before the first room |
| `ENTERING ANY` | A room has been drawn |
| `ENTERING SCREEN n` | Room n has been drawn. Several rooms may share it: `ENTERING SCREEN 1, 4` |
| `PRESS FIRE AT ANY` | `BUTTON_SCRIPT` is pressed |
| `PRESS FIRE AT SCREEN n` | The same, in room n |
| `PLAYER GOT SOMETHING` | An object, key or refill. `HOTSPOT` is 1, 2 or 3 |
| `PLAYER KILLS ENEMY` | `EN_T` is its type and `EN_N` its number, 0 to 2 |
| `ENEMY TOUCHED` | An enemy hits the player. Once for each collision |
| `SPECIAL TILE TOUCHED` | The middle of the player is in a tile with behaviour 128. In every step |
| `TILE PUSHED` | A box has moved, with `PLAYER_PUSH_BOXES` |

Rooms go back to how they are in the map every time you enter them. What has changed has to be changed again in `ENTERING SCREEN`, looking at a flag.

## Conditions

| | |
|---|---|
| `IF a = b`, `<>`, `<`, `>`, `<=`, `>=` | Between any two values |
| `IF PLAYER TOUCHES x, y` | The middle of the player is in this tile |
| `IF PLAYER IN_X x1, x2`, `IN_Y y1, y2` | The player is between those characters. A tile is 4 |
| `IF PLAYER FALLING`, `NOT FALLING`, `STILL` | |
| `IF TRUE` | Always |

## Values

Numbers from 0 to 254, flags, and these:

| | |
|---|---|
| `NPANT`, `OPANT` | Room. In `ENTERING`, both are the new one |
| `PX`, `PY` | Player, in characters |
| `TX`, `TY`, `TN` | Tile where the middle of the player is, and which tile is there |
| `LIFE`, `OBJS`, `KILLED` | Life, objects, enemies killed |
| `HOTSPOT` | Last thing got |
| `EN_T`, `EN_N`, `EN_X`, `EN_Y` | Enemy, in the sections about them |
| `MOVED_X`, `MOVED_Y`, `MOVED_TILE` | Where the box is now, and the tile it has covered |
| `TILE AT x, y`, `BEH AT x, y` | Tile of the room, and its behaviour |
| `PARAM` | Value of `RERUN` |
| `EMPTY` | What an empty item slot has |

`$$1` is the flag whose number is in flag 1.

## Commands

| | |
|---|---|
| `$1 = v`, `INC $1 v`, `DEC $1 v` | Also with `NPANT`, `PX`, `PY`, `LIFE`, `OBJS`, `KILLED`, `EN_T`, `EN_X`, `EN_Y` and `PARAM` |
| `SET TILE x, y = t` | Changes a tile, with its behaviour |
| `SET BEH x, y = b` | Changes only what it does |
| `PRINT TILE x, y = t` | Changes only how it looks |
| `DECOS`, lines of `x, y, t`, `END` | Many tiles, in less bytes |
| `GET ITEM SET $f` | If the item slot is empty, takes the tile where the player is, and sets flag f to 1. `ITEM SLOT = n`, at the top, says which flag is the slot |
| `WARP TO n, x, y` | To room n, tile x, y |
| `TEXT BOX "..."` | Shows a text until a jump or script key is pressed. `\|` starts a new line. Only capitals. `TEXT WIDTH = n`, at the top, up to 28. 24 if you say nothing |
| `SHOW` | Draws the changes now |
| `PAUSE n` | n pictures, 50 or 60 per second |
| `RECHARGE` | Full life |
| `EXTERN n, m` | Calls `do_extern_action (n, m)`, in `custom.h` |
| `CALL name` | Runs `SUB name`, which is written as a section |
| `BREAK` | Ends the section, or the `SUB` |
| `RERUN v` | Starts the section again, with `PARAM = v` |
| `WIN GAME`, `GAME OVER` | |

## Memory

You only pay for what the script uses: the interpreter is made for each game.

| | Bytes |
|---|---|
| Everything scripting adds to `games/lamp` | 1,586 |
| The interpreter | 420 |
| The script | 164 |
| Its texts | 172 |
| Text boxes, and the calls from the engine | The rest |

Texts take 5 bits per letter, and the same text written twice is stored once. Scripts of MK1 games are between 88 and 613 bytes.

## Differences with MK1

- `PX`, `PY`, `EN_X`, `EN_Y`, `IN_X` and `IN_Y` are in characters, not pixels.
- Not available: `SOUND`, `TEXT` (use `TEXT BOX`), `DIALOG`, `HIDE_HOTSPOTS`, `DONT_MAKE_FANTIES`, and what MK1 v6 added. MSC4 stops with an error if you use them.
- `TILE PUSHED` and `MOVED_...` are from MK1 v3.100.
- `ROOMS = n` is not needed.

## The compiler

`src/utils/msc4.exe`, and `msc4` for Linux, are built from the submodule `msc4`, which is the MSC4 repository. The ZX81 target is there, in `msc4zx81.bas`. To build them again you need FreeBASIC 1.10.1:

    git submodule update --init
    tools/update_msc4.sh

You do not need the submodule or FreeBASIC to make a game.
