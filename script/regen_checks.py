#!/usr/bin/env python3
################################################################################
#
# Regenerate the CHECK lines of the ikos-import regression tests.
#
# Author: Alternative Intelligence (NIKOS)
#
# Contact: https://github.com/alternative-intelligence-cp/nikos
#
################################################################################
"""Regenerate the CHECK lines of the ikos-import regression tests.

Each regression test is a LLVM assembly file (.ll) interleaved with FileCheck
directives describing the expected Abstract Representation (AR). This tool runs
ikos-import on a test and rewrites its CHECK lines from the actual output.

The existing CHECK lines are aligned with the actual output using a sequence
diff, so that each block of CHECK lines keeps its place next to the LLVM
definition it documents. CHECK-LABEL lines are preserved when their label still
matches the output.

Review the resulting diff carefully: this tool makes the tests agree with the
current output, it does not check that the output is correct.

Usage:
  regen_checks.py <file.ll>... [--dry-run] [--diff] [--failing-only]
  regen_checks.py --batch <directory>... [--dry-run] [--diff] [--failing-only]

The paths of the tools are given with --ikos-import and --file-check, or with
the environment variables IKOS_IMPORT and FILE_CHECK (defaults:
build/frontend/llvm/ikos-import, and FileCheck or FileCheck-20 in the PATH).
"""

import argparse
import difflib
import os
import re
import shutil
import subprocess
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IKOS_IMPORT = os.environ.get(
    'IKOS_IMPORT',
    os.path.join(REPO_ROOT, 'build', 'frontend', 'llvm', 'ikos-import'))
FILE_CHECK = os.environ.get('FILE_CHECK',
                            shutil.which('FileCheck') or
                            shutil.which('FileCheck-20') or 'FileCheck')

# Options used by the regression test scripts (see */runtest)
IKOS_IMPORT_OPTS = ['-format=text', '-order-globals', '-allow-dbg-mismatch']

CHECK_RE = re.compile(r'^;\s*(CHECK(?:-LABEL)?):\s?(.*)$')


def run_ikos_import(path):
    '''Run ikos-import on the given test, return the output lines or None'''
    try:
        result = subprocess.run([IKOS_IMPORT] + IKOS_IMPORT_OPTS + [path],
                                capture_output=True,
                                text=True)
    except OSError as e:
        sys.exit('error: cannot run %s: %s' % (IKOS_IMPORT, e))
    if result.returncode != 0:
        sys.stderr.write('%s: ikos-import failed:\n%s\n' %
                         (path, result.stderr.strip()))
        return None
    return [line for line in result.stdout.splitlines() if line.strip()]


def run_file_check(path):
    '''Run ikos-import and FileCheck on the given test, return True if it passes'''
    try:
        ikos_import = subprocess.Popen([IKOS_IMPORT] + IKOS_IMPORT_OPTS + [path],
                                       stdout=subprocess.PIPE,
                                       stderr=subprocess.DEVNULL)
    except OSError as e:
        sys.exit('error: cannot run %s: %s' % (IKOS_IMPORT, e))
    try:
        file_check = subprocess.run([FILE_CHECK, path],
                                    stdin=ikos_import.stdout,
                                    capture_output=True)
    except OSError as e:
        ikos_import.kill()
        sys.exit('error: cannot run %s: %s' % (FILE_CHECK, e))
    finally:
        ikos_import.stdout.close()
        ikos_import.wait()
    return ikos_import.returncode == 0 and file_check.returncode == 0


def regenerate(lines, actual):
    '''Return the lines of the test with regenerated CHECK lines

    lines: the lines of the test file (without newline)
    actual: the lines of the actual ikos-import output
    '''
    check_indices = []
    check_kinds = []
    expected = []
    for i, line in enumerate(lines):
        m = CHECK_RE.match(line)
        if m:
            check_indices.append(i)
            check_kinds.append(m.group(1))
            expected.append(m.group(2))

    # Align the expected lines with the actual lines. Each expected line is
    # mapped to the actual lines replacing it; inserted lines are attached to
    # the previous expected line.
    if not expected:
        # No CHECK line to align with: append the whole output
        return lines + [format_check('CHECK', line) for line in actual]

    replacements = [[] for _ in expected]
    matcher = difflib.SequenceMatcher(None, expected, actual, autojunk=False)
    for tag, i1, i2, j1, j2 in matcher.get_opcodes():
        if tag == 'equal':
            for k in range(i2 - i1):
                replacements[i1 + k].append(actual[j1 + k])
        elif tag == 'replace':
            replacements[i1].extend(actual[j1:j2])
        elif tag == 'insert':
            # Inserted lines are attached to the previous expected line, or
            # to the first one when the output starts with new lines
            anchor = i1 - 1 if i1 > 0 else 0
            replacements[anchor].extend(actual[j1:j2])
        # 'delete': the expected lines are dropped

    # Rebuild the file
    result = []
    check = iter(zip(check_kinds, expected, replacements))
    for i, line in enumerate(lines):
        if not CHECK_RE.match(line):
            result.append(line)
            continue
        kind, old, new = next(check)
        if kind == 'CHECK-LABEL':
            matches = [k for k, n in enumerate(new) if old in n]
            if matches:
                # The label still matches: keep it, and put the lines that
                # precede it in the output before it
                k = matches[0]
                result.extend(format_check('CHECK', n) for n in new[:k])
                result.append(line)
                new = new[k + 1:]
            elif new:
                # The label changed: the first line becomes the new label
                result.append(format_check('CHECK-LABEL', new[0]))
                new = new[1:]
            kind = 'CHECK'
        result.extend(format_check(kind, n) for n in new)
    return result


def format_check(kind, text):
    '''Return a CHECK line of the given kind'''
    return '; %s: %s' % (kind, text) if text else '; %s:' % kind


def process(path, dry_run=False, show_diff=False, failing_only=False):
    '''Regenerate the CHECK lines of the given test, return True on success'''
    if failing_only and run_file_check(path):
        print('%s: passing, skipped' % path)
        return True

    actual = run_ikos_import(path)
    if actual is None:
        return False

    with open(path) as f:
        lines = f.read().splitlines()
    new_lines = regenerate(lines, actual)

    if new_lines == lines:
        print('%s: unchanged' % path)
        return True

    if show_diff:
        sys.stdout.writelines(
            difflib.unified_diff([l + '\n' for l in lines],
                                 [l + '\n' for l in new_lines],
                                 fromfile='a/' + os.path.basename(path),
                                 tofile='b/' + os.path.basename(path)))

    if dry_run:
        print('%s: would be updated' % path)
        return True

    with open(path, 'w') as f:
        f.write('\n'.join(new_lines) + '\n')

    if run_file_check(path):
        print('%s: updated' % path)
        return True
    else:
        print('%s: updated, but FileCheck still fails' % path)
        return False


def main():
    parser = argparse.ArgumentParser(
        description='Regenerate the CHECK lines of ikos-import regression tests')
    parser.add_argument('paths', nargs='+', help='test files, or directories with --batch')
    parser.add_argument('--batch', action='store_true', help='process every .ll file of the given directories')
    parser.add_argument('--dry-run', action='store_true', help='do not modify the tests')
    parser.add_argument('--diff', action='store_true', help='show the changes')
    parser.add_argument('--failing-only', action='store_true', help='only regenerate failing tests')
    parser.add_argument('--ikos-import', metavar='PATH', help='path to ikos-import')
    parser.add_argument('--file-check', metavar='PATH', help='path to FileCheck')
    args = parser.parse_args()

    global IKOS_IMPORT, FILE_CHECK
    if args.ikos_import:
        IKOS_IMPORT = args.ikos_import
    if args.file_check:
        FILE_CHECK = args.file_check

    paths = []
    for path in args.paths:
        if args.batch:
            paths.extend(
                os.path.join(path, f) for f in sorted(os.listdir(path)) if f.endswith('.ll'))
        else:
            paths.append(path)

    ok = True
    for path in paths:
        ok = process(path, args.dry_run, args.diff, args.failing_only) and ok
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
