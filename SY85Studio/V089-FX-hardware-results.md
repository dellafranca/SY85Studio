# v0.89 hardware validation: effect parameter mapping

the maintainer's physical SY85, Voice edit buffer, 239-byte validated VC frames. Tests collected interactively; no patch store required. These are observations, not proof that every algorithm or outgoing parameter-change message uses the same encoding.

## Shared packed layout

Both tested groups occupy a 24-byte region, followed by two level bytes; FX2 starts 26 bytes later than FX1. F1–F4 each occupy a candidate four-byte region and F5–F8 a candidate two-byte region. Only the low byte of each region changed in these captures; the upper bytes were zero. Do not assume base-128 or other multi-byte order until larger values are captured.

| Slot | FX1 last byte | FX2 last byte | FX1 relative | Candidate width |
|---|---:|---:|---:|---:|
| F1 | 45 | 71 | 3 | 4 |
| F2 | 49 | 75 | 7 | 4 |
| F3 | 53 | 79 | 11 | 4 |
| F4 | 57 | 83 | 15 | 4 |
| F5 | 59 | 85 | 17 | 2 |
| F6 | 61 | 87 | 19 | 2 |
| F7 | 63 | 89 | 21 | 2 |
| F8 | 65 | 91 | 23 | 2 |

## Hall 1 (algorithm 1, FX1)

| Slot | Parameter | Observed low byte (hex) | Display/notes |
|---|---|---|---|
| F1 | Reverb time | 19 -> 18 -> 17 | user confirmed 2.5 -> 2.4 s on first step; do not extrapolate across full range (see Exciter > Reverb) |
| F2 | High | 08 -> 07 | position verified; exact displayed values not independently reported |
| F3 | Diffusion | 0A -> 09 | position verified; manual range 0–10 |
| F4 | Density | 04 -> 03 | position verified; manual range 0–4 |
| F5 | ER/Rev balance | 37 -> 36 | raw 55 -> 54, preceding F4 also appeared in stale baseline; percent range 0–100 |
| F6 | Low gain | 06 -> 05 | user confirmed 0 -> -2 dB; (raw - 6) * 2 |
| F7 | High gain | 06 -> 05 | same byte progression, user instructed 0 -> -2 dB; same gain mapping candidate |
| F8 | LPF | 14 -> 13 | user confirmed 10 -> 9 kHz |

User supplied full LPF label sequence from maximum to minimum. Reversed for raw lookup, contiguous-index assumption anchored by two Hall1 readings plus two Exciter/Reverb readings:
0..25: 1.0, 1.1, 1.2, 1.4, 1.6, 1.8, 2.0, 2.2, 2.5, 2.8, 3.2, 3.6, 4.0, 4.5, 5.0, 5.6, 6.3, 7, 8, 9, 10, 11, 12, 14, 16, Thru (kHz).
The later report showed LPF raw 0 after user explored the complete list. Exact endpoint display/raw pairs could be tested if needed.

## Exciter > Reverb (algorithm 38, FX2)

| Slot | Parameter | Observed low byte (hex) | Hardware display |
|---|---|---|---|
| F1 | HPF | 08 -> 07 | 3.2 -> 2.5 kHz, nonlinear; full list not yet known |
| F2 | Enhance | 1D -> 1C | 29 -> 28 (direct) |
| F3 | Exciter level | 54 -> 53 | 84 -> 83 (direct; earlier one-step stale readings) |
| F4 | Reverb time | 09 -> 08 | 1.2 -> 1.1 s; differs from earlier Hall1 observations |
| F5 | High | 08 -> 07 | 0.9 -> 0.8; locally (raw+1)/10 |
| F6 | Initial delay | 29 -> 28 | 41 -> 40 (ms), direct in sampled range |
| F7 | LPF | 0E -> 0D | 5.0 -> 4.5 kHz, same LPF table |
| F8 | Reverb level | 18 -> 17 | 24 -> 23, direct |

FX1 changed during FX2 F2 to EQ > Delay (algorithm 53); compare FX2 block independently since FX2 type did not change. All later FX2 captures had stable FX1 data.

## Analysis / implementation boundaries

- Existing catalog: 91 algorithms (90 processing types and Through), 712 populated slots, 101 distinct literal labels before normalisation. 41 LPF slots, 66 low/high gain slots, 36 exact High labels, 36 equivalent reverb-time labels. Reuse semantic codecs, not 712 independent implementations. Same name alone doesn't guarantee same bounds.
- Yamaha Feature Reference appendix (pp. 274–284) supplies algorithm-specific displayed ranges. Hall1 and Exciter > Reverb both list reverb time 0.3–30 s and High 0.1–1.5; this does NOT determine raw mapping. Reverb time reports disagree with a universal linear formula. Preserve those observations; don't extrapolate.
- Official MIDI Data Format parameter change tables supply addresses (FX1 10–17, FX2 20–27) but indicate unknown effect-specific value ranges. Bulk captures verify locations for these two types, not live packet semantics or other modes. Hardware RX observation or explicit safe edit/send/readback required before enabling live writing. For the next build, validated low-byte staged edits can be extended where full ranges and encodings are known; unknown bytes must be retained, high-byte values protected.
- Prioritize signed gain, time >127, modulation frequency and pitch families with representative captures only, plus Voice/Performance readback regression. Test endpoints/rollover rather than eight parameters of every type. Do not use the first-stage raw byte range as a universal slider range.
- Capture UX: baseline/readback can be stale if copied immediately. Disable Mark/Copy until readback finishes, and identify the transfer/revision used instead of silently presenting an older snapshot.

References:
- Yamaha Feature Reference, appendix, pp.274–284: https://uk.yamaha.com/files/download/other_assets/4/317144/SY85E2.pdf
- Hall1 table: https://audio.manualsonline.com/manuals/mfg/yamaha/sy85.html?p=275
- Exciter > Reverb table: https://audio.manualsonline.com/manuals/mfg/yamaha/sy85.html?p=279
- Yamaha MIDI Data Format: https://usa.yamaha.com/files/download/other_assets/0/317140/SY85E3.pdf
