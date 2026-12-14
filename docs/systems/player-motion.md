# Player motion and update time (IM-013A)

Confirmed by localized static analysis of WOE.EXE, SHA-256 `bf7993043dc648024656950845a52249875bd91f72def9b8eb3fbc4c4171b3d8`. All instruction offsets below use Ghidra segment 1042; add 0620h for the executable file offset. The coordinate commits are those already identified in [RE-006](../original/woe-rsc.md#basic-movement-collision-re-006).

| Quantity | Confirmed behaviour | Instructions (hex) |
|---|---|---|
| Time base | Installs CS:61B1 in interrupt vector 08h. PIT channel 0, mode 3, divisor 1233h (4659), gives approximately 256.10 interrupts/s at the nominal PC clock. Each IRQ increments the 16-bit CS:624D. The live path exchanges that counter with zero and stores the elapsed count in GS:98F6. Mode 2 instead reads a word from a six-byte record. | 0AA0–0AC8, 61B1–61B9, 1588–159D, 2D64–2D6B, 16C4–16E5 |
| Angle | GS:98AE is a word, 4096 units/turn. Zero faces +X; a positive quarter turn faces +Y. Before translation the host adds the signed product of GS:98C4 and elapsed ticks shifted right by 8, then masks with 0FFFh. No fractional turn is carried by this instruction sequence. | 361C–363B; [camera basis](normal-renderer.md) |
| Digital longitudinal input | Let T be the word at FS:[182Fh + 2 × current cell attribute 5 high nibble]. Action +03 adds T >> 3 to signed GS:98BC, capped at +10E0h; action +02 subtracts it, floored at −21C0h. Either modifier byte +19h/+1Ch doubles the limits. The negative speed follows the heading; the positive speed reverses it. | 26BB–2733, C6C0–C737 |
| Digital turning and strafing | With modifier +16h clear, action +00 sets turn to +0400h and +01 to −0400h (±0800h with speed modifier). This yields ±4 or ±8 heading units per timer tick. With +16h set, the same keys select signed lateral speed −10E0h/+10E0h respectively, also doubled by the speed modifier. Turn and lateral speed are cleared before input processing each update. | 1838–185F, 26E0–26F8, 2733–2776 |
| Translation | For each nonzero speed, the budget is 1 + ((abs(speed) × elapsed ticks) >> 14) for ordinary positive elapsed counts; zero speed yields zero. The actual multiply is signed 16-bit with DX:AX result and a 16-bit shifted output. Longitudinal and lateral budgets are separate, at GS:9820 and GS:983C. The lateral heading adds 0400h modulo 4096. DX is adjusted by DX >> 1 before the lateral direction call, **after** the budget is computed. | 363C–366D, 367F–36C2 |
| Spatial unit | GS:98B2/98B6 are signed-displacement 16.16 cell coordinates. The direction helper uses the quarter-turn table GS:BB82, taking quadrant and speed sign into account. Its four quadrant branches set signed X/Y increments to ±0400h, i.e. 1/64 cell per successful axis step. Dispatch through FS:[1E8Bh+BX] selects the stepping path. | C6C0–C7E2, 36C9–3716; RE-006 writes at 39F6 and 3A30 |
| Longitudinal decay | If GS:98BC is nonzero, the update moves it toward zero by T >> 4, clamps at zero and stores the result. Both the input increment and decay are per execution of their handlers. Elapsed ticks enter separately when forming the translation budget. | 391D–3962 |

## Terrain acceleration table (IM-013A.2)

Both readers pack the integer X/Y cell bytes into index `256*y+x` and load `GS:[25FDA2h+index]` (1042:26BB–26D4 and 3926–393F). Subtracting the RE-006 spatial base 24FD22h gives 10080h, the offset of **A5**. Its high nibble selects one of 16 little-endian words at FS:182Fh; the earlier A9 attribution was incorrect. The decay routine rereads the current cell after the translation step.

| A5 high nibble (hex) | T (hex) | Input increment, T >> 3 (decimal) | Decay, T >> 4 (decimal) |
|---|---:|---:|---:|
| 0 | 0A00 | 320 | 160 |
| 1 | 0B40 | 360 | 180 |
| 2 | 0CDB | 411 | 205 |
| 3 | 0F00 | 480 | 240 |
| 4 | 1200 | 576 | 288 |
| 5 | 1680 | 720 | 360 |
| 6 | 1E00 | 960 | 480 |
| 7 | 2D00 | 1440 | 720 |
| 8–F | 5A00 | 2880 | 1440 |

Values are longitudinal speed-register units per handler execution. The digital input handler applies the signed increment and the direction-specific cap before translation. The later decay applies whenever speed is nonzero, including while input is held. It moves either sign toward zero without overshoot (1042:3948–395D). The speed modifier doubles the caps; both shifts still use the same T.

To verify the table directly, read 32 bytes starting at file offset 111EFh of the reference executable: `xxd -g1 -s 0x111ef -l 32 original/WOE.EXE`. The documented FS:1CC8/file 11688h correspondence gives FS base F9C0h. Compare the two indexed reads and logical shifts in the IM-013A disassembly extracts.

## Oblique steps and budget order (IM-013A.3)

**Confirmed by static control flow, for unobstructed motion.** Each channel has a separate GS state block, with BP=0 for longitudinal motion and BP=001Ch for lateral motion. Let H be its heading (player heading or player heading + 0400h, modulo 1000h). C6C0 negates the signed direction input. If the result is negative, the effective heading is H + 0800h modulo 1000h. Thus positive longitudinal speed reverses the direction. At 36A7–36C0 the lateral channel passes its signed speed plus its arithmetic half and uses the quarter-turn offset.

* **Direction.** At C70B–C737 let i be the low ten bits of the effective heading. Read unsigned magnitudes Y=T[i], X=T[1023−i] from the 32-bit quarter-turn table GS:BB82. C744–C79F swaps X and Y in quadrants 1 and 3. The signs of the coordinate increments in quadrant order are (+,+), (−,+), (−,−), (+,−). Each increment has magnitude 0400h in 16.16 cell coordinates.
* **Axis selection.** At C7A0–C7C2 a zero Y selects X only, and a zero X selects Y only. Otherwise Y goes first when `((H + 0200h) & 0400h) != 0`; X goes first otherwise. This octant test also specifies the order at octant boundaries. FS:1E8B (EXE 1184Bh) contains the four near offsets 3994h, 39C9h, 39FEh and 3A7Dh for X only, Y only, X first and Y first.
* **Distribution.** Write M for the table magnitude on the first axis and m for the other. C7C2–C7DD initializes signed error E=2m−M at GS:[BP+9830h], saving increments 2m and 2m−2M at +9834h and +9838h. Each oblique dispatch requests the first axis. If the incoming E is nonnegative (including zero), it then requests the other axis and adds 2m−2M to E. Otherwise it adds 2m alone. Both branches spend one budget unit and store E (39FE–3A7C, 3A7D–3AFB). C6C2–C6F5 reuses the saved phase for the same H, negating both signed increments on reversal. A changed H rebuilds the state.
* **Interleaving.** At 36C3–371C each iteration dispatches once for a nonzero longitudinal budget, stores remaining DX, then does the same for the lateral budget. The loop flag at FS:1E8A leads back to 36C3 at 383E–3844. Once one channel is exhausted the other continues alone. There is no combined-vector normalization in this sequence.

Verify using the existing `Re004Host.java` at C744 (through C7E2), 36C3, 383E, 3A36 and 3AB5, and the IM-013A extract at C6C0. The private focused disassembly is `research/dumps/im013a3-steps.log`.

**Implementation boundary.** The budget counts steps, not cells or a normalized diagonal vector. In particular a nonzero speed still yields one step request when the product rounds to zero. The 80h clamp at 3967 onward is later than the movement integrator and does not establish a cap on GS:98F6 for turning or translation. Alternate input paths remain unverified here. No dynamic trajectory comparison was made.

To reproduce, use the existing read-only Re004Host.java disassembler on the named instruction ranges. The private extracts are in `research/dumps/im013a-motion.log` and `im013a-timing.log`. Ghidra can display near-call targets normalized to segment 1000; subtract 0420h from those offsets to express them in segment 1042.


## IM-016F.2 — DOS instance contact, level 000

In DOSBox-X use the IM-016D drive, control and pose helpers on the private
game copy. At 0866:1555 select the area of entity 24. Hold forward and
set heading 0800h. At the X-only step entry 0866:3994, once EBP=0 and
GS:9828h is −0400h, set X=7DF000h and Y=058000h. The instance centre
at GS:5FAE7h remained (7D8000h,058000h) throughout the trace.

| X before probe | Candidate X at 0866:39BD | Carry after occupancy | X after step |
|---|---|---|---|
| 7DF000h | 7DEC00h | 0 | 7DEC00h |
| 7DEC00h | 7DE800h | 1 | 7DEC00h |

Y stayed at 058000h. Read EDI, ESI and EFLAGS at 39BDh and the committed
pair at GS:98B2h. Repeating the boundary probe and stopping at its taken
branch target 0866:3AFCh verified the retained X before further simulation.
The Release PlayerMotion entry point produced the same two positions with
the same initial pose and two single-step forward updates (zero ticks).
This comparison covers the axial contact. In the uninterrupted DOS trace,
the next simulation update began a step at (7DEE00h,058200h). The cause
of that subsequent displacement and full-frame trajectory equivalence
remain unresolved.

## IM-017E — Level 000 door contact

DOSBox-X, reference WOE.EXE identified above. At 0866:1555h set the pose,
seed the IM-017B use phase 04h and run DA39h to DB43h for each door tick.
Read +08h and A9 after the tick. Prepare a forward step at C6F6h with
EBP=0, SI=heading and DX=1. Read GS:98B2h/98B6h at the selected step's
return. The private capture `research/validation/im017e/collision.log`
has SHA-256 `ef275c53e4c695e10addd30d8420c30b218ab432978bc6f0830d053d373a2f17`.

| DOS probes (capture lines) | Result |
|---|---|
| Linked vertical leaves 50–51 and lateral leaf 78 (1–81) | Both block through 1Ch, admit movement at 20h and block again at 9Ch. The player's cell or a diagonal neighbour of the last leaf holds the entire group open. Returning during closure allows 9Ch to advance to 98h. |
| Both approaches and full crossings (82–127) | GS:986Eh/987Eh supply signed leading offsets of 6800h. From X=128000h, the last accepted north-side Y is 379400h or 3F9400h. With A9=50h, 116 positive Y steps reach 396400h or 416400h. Relocating the player to the centre during closure leaves the next step blocked. |
| Diagonal lateral leaves 105 and 139 (128–193) | Closed A9 is 90h or A0h, becoming 60h or 70h at 20h. With the transverse endpoint at 58, both axial probes reject diagonal targets 7 through 58 inclusive at contact and accept the adjacent targets 6 and 59. |
| Oblique contact (1–5, 194–197) | The second probe uses the first attempted coordinate in EDI or ESI even after a veto (39FEh–3AFBh). At (128000h,379800h), heading 1FFh slides 400h along X and 200h holds position. Leaf 116 shows the rotated case. The same order applies to entity 24. |
| Open jamb, 12 forward and 17 strafe steps (198–205) | From X=126000h at either north-side limit, a forward veto at 3AFCh clears that channel's remaining budget. The lateral channel reaches X=12A400h while Y holds. |

## IM-020A — Player state and special movement

Level 000, first gameplay update, DOSBox-X CS:185Fh. GS words are hexadecimal.

| GS | Initial | Meaning |
|---|---|---|
| 98B2/98B6 | 218200/7B8200 | X/Y, 16.16 dwords |
| 98AE | EE8 | Heading |
| 98BC/BE/C0/C2/C4 | 0 | Longitudinal speed, stride, strafe, bob phase, turn |
| 16A5A | FFD0 | Resting view height |
| 98DA; A610–A61E | FFFF | Vitality; shields, communications, HUD control, bio support, weapons, radar, infrared, battery (471Fh; FS:532B) |
| 98F6/98F8 | 8/8 | Elapsed/accumulated IRQ ticks |
| A1FF | 1 | Scan radius |

Either Shift doubles speed limits. Alt+Left/Right strafes. In automap, Tab+arrows scroll. Visor regions set the same channels (2393h–2427h). Moving bob advances every 16 ticks, twice as fast outside [−2D10h,+2D10h). Stride drives HUD marks. Script 02h centers X/Y, assigns heading and clears three velocities (6A23h).

After longitudinal and lateral steps, 371Dh reads A9 low. A/B/C/D push +X/+Y/−X/−Y through collision, 400h per step, budget 1+⌊ticks/2⌋. Eight ticks yielded 1400h without input or bob. Controlled substitutions used level 000. Level 008 contains 222 westward cells.

A5 high selects traction and temperature, low selects radiation. Every time the accumulated count reaches 64 ticks or more, [infrared drain at 1A17h](../original/driver-loader.md#im-027a--order-within-a-play-pass) precedes exposure. 1A4Ch tests severity/threshold (FS:1F76/1F56, radiation; 1F86/1F66, temperature). Zero skips, bit seven triggers, otherwise RNG must exceed threshold. Green/blue flashes rise 16, cap 63, decay two. Accumulator resets.

At 1BC5h, `q=uint16(ticks*FSword[265E+2*A0]>>5)`; gain=`q*(8000h+(A616>>1))>>16`. Overflow repairs suit words cyclically, four per unit. Cell changes deduct FSword[53F9h+2×radius], reducing unaffordable radii. Sonar costs 3000h with healthy HUD control. A614 thresholds 2000h/8000h select offline/impaired/healthy. [HUD bars and alarms](hud.md)

WoE owns these rules, PIT conversion and readouts. Vortex supplies input, animation intervals and indexed composition. [DOS probes](../../research/validation/im020a/observations.txt) · SHA-256 `b01ee424b900634747164064f258fc970acd6f299c5257c6c74e9c6f767b2a03`

## IM-020B — Environmental state in gameplay

The play session owns health, the eight suit words and the original random stream. After movement each gameplay update reads A0 and A5 at the resulting position. The elapsed PIT count is added as a 16-bit word. At 64 or above, radiation then temperature are evaluated once, excess ticks are discarded, and the flash channels decay. Recharge uses the elapsed count of each individual update. The measured eight-tick sample gives 51 units, while two four-tick updates give 25 each because each update truncates independently. [Player state](../../src/player/player_state.cpp) · [Regression tests](../../tests/player_state.cpp)

DOSBox-X probes at 0866:1A4C–1AF2 used controlled A5 and random bytes, difficulty 1 and full systems except where indicated. F244h subtracts the difficulty-scaled loss from shields and twice that amount from one functioning system selected in up to ten draws. F2E0h compares the next byte shifted left eight with the resulting bio support word. At support 8000h, draws 127/128 left health at FFFFh/FEFFh for A5=74h. Two extreme exposures (A5=FFh) left health and all suit words at 7FFFh. With GS:14639h set, both flashes still reached 14 and all words stayed full. [DOS observations, lines 2–6](../../research/validation/im020b/observations.txt) · SHA-256 `72472bfcae3456f5e54b2f8c38721c39e4900adf1f62723ffac7fd9422cff43c`

## IM-020C — Special movement

Each pass attempts one longitudinal step, one lateral step and one environmental step in that order. The A9 lookup uses the resulting cell and the same footprint and occupant checks as axial walking. A blocked push consumes its step. The environmental channel leaves stride and bob at rest when there is no voluntary motion. In level 008 at (16,20), heading 800h, eight PIT ticks move X from 108000h to 106C00h. [Original measurements](../../research/validation/im020a/observations.txt) · [Regression tests](../../tests/player_special_motion.cpp)

Script action 02h reads X, Y and heading. The host applies the last destination when the event succeeds. Keyboard use clears the current voluntary movement before translation. Periodic relocation follows translation. Held keys take effect on the next update. In the automap, R consumes vertical arrows before Tab pans the map. Tab diverts the arrows from player motion.

From the repository root, run `build/Release/WrathOfEarthRE --pose drift-008 --scale 2` and leave movement keys released. For keyboard control and the initial briefing, run `build/Release/WrathOfEarthRE --scale 2`. Arrows move or turn, either Shift runs, Alt+Left/Right strafes, F6 opens the automap and F1 restores search mode.
