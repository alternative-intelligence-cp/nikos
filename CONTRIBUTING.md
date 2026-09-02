# Contributing to NIKOS

Bug reports, feature requests, documentation improvements and pull requests
are welcome.

## Building and testing

The prerequisites and the build steps are described in the
[README](README.md#building-from-source). To run the test suite:

```bash
cd build
make check
```

`make check` builds the test programs and runs `ctest`. The suite contains the
unit tests of `core`, the regression tests of the `ikos-pp` passes and of
`ikos-import` (LLVM assembly files with FileCheck directives, see
[doc/LLVM20_AR_CHANGES.md](doc/LLVM20_AR_CHANGES.md)), and the regression tests
of the analyses (`analyzer/test/regression/`, one directory per checker with a
`runtest` script and C or C++ programs whose expected results are written in
comments).

## Pull requests

1. Fork the repository and create a branch from `main`: `feature/<name>` for a
   feature, `fix/<name>` for a bug fix.
2. Keep commits focused, with a message that explains the change.
3. Add a regression test for every bug fix and every new feature, and update
   the documentation and `CHANGELOG.md` when the behavior of the tools changes.
4. Run the test suite, and `script/run-clang-format` on the modified C++ files.
5. Open a pull request against `main`. The continuous integration builds and
   tests the branch on Linux and macOS; it must pass.

## Code style

- C++17, formatted with the `.clang-format` configuration of the repository;
  the conventions are described in
  [doc/CODING_STANDARDS.md](doc/CODING_STANDARDS.md). Public APIs are
  documented with Doxygen comments.
- Python 3 for the drivers under `analyzer/python/ikos/`, following PEP 8.

## Reporting issues

Please open a [GitHub issue](https://github.com/alternative-intelligence-cp/nikos/issues)
with:

- the operating system and the LLVM version (`llvm-config-20 --version`),
- the NIKOS version (`ikos --version`),
- the steps to reproduce the problem, ideally with a small C or C++ file,
- the expected and actual behavior, and the relevant output.

## License

NIKOS is distributed under the
[NASA Open Source Agreement (NOSA) version 1.3](LICENSE.txt). By submitting a
pull request, you agree that your contribution is licensed under the same terms.
