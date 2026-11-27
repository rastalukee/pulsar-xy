# Machine development

This repository holds Pulsar (`machines/pulsar`, a note player) and its firmware extension Pulsar snapshot
(`extensions/pulsarsnap`). Read README.md and use the [Open-XY SDK](https://github.com/etcetc000/open-xy) on
`staging`, normally checked out beside this repository as `../open-xy`.

1. Read the SDK's [machine API](https://github.com/etcetc000/open-xy/blob/staging/docs/api.md) (Note players,
   Firmware extensions) and [UX conventions](https://github.com/etcetc000/open-xy/blob/staging/docs/ux.md).
2. Implement through public `<opxy/...>` headers only: no assembly, raw firmware addresses or platform code.
   Note callbacks never allocate, block, log, do I/O or draw. Do not edit the SDK to make the machine work;
   propose a separate SDK pull request against `staging`.
3. Keep `definition.json` parameters (index, id, mapping, enum labels) stable: projects save values by index.
   Add new parameters only after the last one.
4. Screen: the OP-XY keyboard is two rows of identical round keys (upper row with gaps at E-F and B-C); never draw
   piano keys. Grayscale, the device font, filled silhouettes. Keep the artwork below y=38 (the SDK's
   two-page header block at the top of the artwork; display.cpp draws it). `artwork.py` regenerates
   `panel.svg.fragment` and `art.hpp`.
5. Check: `python ../open-xy/sdk.py test --machine machines/pulsar --extension extensions/pulsarsnap`
   (add `--firmware` for the native compile). Keep QA.md current with every change a person would check on a
   device, and docs/manual.md with every change a player would notice. `docs/rhythms.md` and `docs/images/keys.svg`
   are generated (`python tools/rhythms_doc.py`, `python tools/keys_svg.py`); regenerate them after changing
   the rhythm data or the keys.
