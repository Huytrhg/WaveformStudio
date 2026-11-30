# OPT-2 - Qt emit macro visibility hotfix

Date: 2026-11-30
Base: cf11cb3d9da1bb2dc75ac42c1340e8b1f03da428
Earlier accepted rollback runtime: 6b067bfaa75b0dc977781bfbc95cfaf63c485e5b
Accepted hotfix: a1acc6e2a54e878e8a327c93f9f388037e71cfaa
Status: user confirms visibility restored in both renderers and all six
prior Visual Consistency checklist items OK, 2026-11-30.

## User report

"Đã có lỗi nào đó khiến Dancing Particles và Vertical Bars không hiển thị. Các dạng khác hiển thị bình thường"

## Root cause

Both modes newly call SpectrumRenderer::forEachShape and
WfsSpectrumShapes::forEach. Both templates declared their callback
as Emit &&emit and invoked emit(...). Qt normally defines emit as an
empty signal keyword macro. Since Qt headers precede these definitions
in the application, preprocessing silently removes the parameter name
and function invocation. The resulting expressions do not append a
primitive or invoke the downstream painter. The shared CPU route and
GPU primitive array are both affected, as is Export for these modes;
the user's report does not separately establish which renderer was used.
Other modes do not call these helpers. This is a source-level bug, not
evidence of a GPU driver or shader defect. The prior pure C++ geometry
tests passed because they did not reproduce the Qt macro context.

## Narrow correction

Rename callback variable and its invocation to appendShape in both
spectrumshapegeometry.h and spectrumrenderer.h. Exactly two replacements
per runtime header; no formulas, data structures, shaders, renderer
selection, project properties, FFT, Spectrum/overlay timing, NV12,
seek/native presentation or export transport changes.
Do not disable Qt keywords globally or undefine emit in application code.

Update standalone test_spectrum_shapes.cpp to define empty emit before
including the core geometry header, and undefine only its own local macro
afterward. Existing Qt sharedShapeAdapter test checks emitted shape counts
and coverage, but Qt integration tests remain unrun by assistant.

## Reproduction and verification

Exact previous core and test Git blobs
58af4879b69c0a8b80e0e30b051a9f07039e8c32 and
293c57062b988b0094bff3f7b057c115bf7b801e.
Linux g++ -std=c++17 -O2 -Demit= test_spectrum_shapes.cpp:
FAIL 16, exit 1 (first expected nonzero shape count).
Corrected core blob ef7bc704800755f53121ffefa0ae6ab14c23fbf9 and
corrected test blob f3631802a37061a910e3a808387a7fda3a2bda04.
With test-defined macro, g++ C++17 -O2 -Wall -Wextra -Werror -pedantic:
PASS 2,596,633 checks. -O1 -g -fsanitize=address,undefined
-fno-omit-frame-pointer: PASS 2,596,633 checks.
Static check confirms both exact header diffs consist only of callback
renaming. These are geometry assertions, not executed Qt/D3D11 visual
tests. No Windows/Qt integration build or HLSL compilation in this
environment. Visibility on actual user application still needs confirmation.

## User validation

If cf11cb3's seven-file overlay is already installed, overwrite only the
two headers and Clean/Rebuild Release. Test Vertical Bars and Dancing
Particles first in Hybrid GPU, then CPU fallback. Check that the other
three modes remain visible. If both shared modes return, continue the
previous Visual Consistency checklist including one fresh QSV export
and normal paused seek. If still invisible, report renderer mode and
Diagnostics (particularly last error and GPU/fallback counters).
Do not ask for a screen recording or repeat three-encoder benchmark.
No new acceptance yet. If rollback needed, restore original visual
candidate's seven-file runtime scope from 6b067bf, removing new header.
Tests and docs stay GitHub; delivery hotfix ZIP contains only the two
changed runtime headers. Never merge delivery-only snapshot.

## Final Windows result

User: "Dancing Particles và Vertical Bars đã hiển thị trở lại trong Hybrid GPU và CPU fallback. Và mình cũng đã tự kiểm tra checklist Visual Consistency trước đó. Mọi thứ ok rồi nhé"

Hotfix accepted, together with shared shape visual checkpoint. See
OPT2_VISUAL_SHAPES_ACCEPTANCE_2026-11-30.md. No repeated build/ZIP/checklist required for acceptance.
Historical validation instructions above are superseded by this result.
The assistant has not run Windows, Qt integration or HLSL tests; no new
benchmark data provided. Retain corrected macro-context regression test.
