# Third-party notices for the portable KAG scripts

## TextRenderBase.tjs

`TextRenderBase.tjs` is an independent TJS implementation written for this
repository. Its design was informed by the public TextRender markup
documentation and by [3c1u/TextRender](https://github.com/3c1u/TextRender)
(commit/tree as published by Hikaru Terazono), which is licensed under either
the MIT License or the Apache License 2.0, at your option. The original
project's copyright and license notices are:

    Copyright (c) 2020 Hikaru Terazono. All rights reserved.
    Licensed under the MIT License or the Apache License, Version 2.0.

No source code from that project is bundled in this repository; only the
layout/markup behaviour was used as a reference. If you redistribute this
file together with substantial portions of that project, retain its license
and attribution notices.

## artemis-compat PSB reader

When built with `-DARTEMIS_PSB_ROOT=...`, the build compiles
`${ARTEMIS_PSB_ROOT}/pack/psb.cpp` from the artemis-compat repository. That
repository is licensed under **GPL-3.0**. The resulting executable is a
combined work and must be distributed under GPL-3.0 (with corresponding
source), not under this repository's MIT license alone. This dependency is
optional and off by default.
