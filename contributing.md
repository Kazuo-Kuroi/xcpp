# Contributing to xcpp

## For human contributors

- Match the surrounding C code. Use four-space indentation, lowercase
  underscore-separated function and variable names, and uppercase names for
  macros and typedefs. Put a function definition's opening brace on its own
  line and put a control block's opening brace on the same line as its
  condition. Follow the local spacing in declarations, calls, and continuation
  lines. Keep formatting changes local to the code being edited.
- Work in the module that owns the behavior. Macro expansion lives in
  `src/expand.c`, directives in `src/directive.c`, conditional expression
  evaluation in `src/eval.c`, and platform and compiler handling in
  `src/system.c`. Reuse the existing token, diagnostic, and output helpers.
- For a standards change, cite the relevant rule and identify the affected
  modes. Add a focused case to the applicable validation suite for observable
  changes in tokens, output, or diagnostics. Preserve legacy encodings and line
  endings when editing multibyte fixtures or Japanese documentation.
- Build with `./configure` and `make` and exercise `src/xcpp` with the affected
  inputs. The DejaGnu suite described in `INSTALL` uses GCC integration and
  requires additional setup. Report which modes and configurations you tested.

## For coding agents

- Trace the requested behavior through its normal entry point before editing.
  Check relevant gates for standard, post-standard, or legacy preprocessing
  and for standalone, GCC-integrated, or library builds.
- Make focused changes and follow the human style guidance above. Keep
  `configure.ac` and `Makefile.am` in sync with the checked-in `configure`
  and `Makefile.in` outputs if a build change affects them. Check the
  corresponding files in `noconfig/` for affected targets.
- Use a local build and targeted inputs to verify affected behavior. Run
  GCC replacement and integration tests only in an isolated toolchain,
  because the installation hooks modify compiler files. Report the exact checks
  run and any coverage gaps.
- Preserve upstream copyright notices, attribution, and historical records.
