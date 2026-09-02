#!/usr/bin/env python3
################################################################################
#
# Summarize the findings of a SARIF report produced by ikos-report.
#
# This is the integration point of NIKOS with external triage tools. It reads
# a SARIF file and lists the results; it never modifies the analyzed sources.
#
# Author: Alternative Intelligence (NIKOS)
#
# Contact: https://github.com/alternative-intelligence-cp/nikos
#
################################################################################
import argparse
import json
import os
import sys


def parse_arguments(argv):
    parser = argparse.ArgumentParser(
        description='Summarize the findings of a SARIF report')
    parser.add_argument('sarif_file', help='SARIF report produced by ikos-report')
    parser.add_argument('--json', action='store_true', dest='json_output',
                        help='Print the findings as a JSON list')
    return parser.parse_args(argv)


def load_findings(sarif_path):
    ''' Return the list of findings (rule, level, file, line, message) '''
    with open(sarif_path, 'r') as f:
        sarif = json.load(f)

    findings = []
    for run in sarif.get('runs', []):
        for result in run.get('results', []):
            locations = result.get('locations', [])
            physical = locations[0].get('physicalLocation', {}) if locations else {}
            findings.append({
                'rule': result.get('ruleId', 'unknown'),
                'level': result.get('level', 'unknown'),
                'file': physical.get('artifactLocation', {}).get('uri'),
                'line': physical.get('region', {}).get('startLine'),
                'message': result.get('message', {}).get('text', ''),
            })
    return findings


def main(argv=None):
    if argv is None:
        argv = sys.argv[1:]
    opt = parse_arguments(argv)

    if not os.path.isfile(opt.sarif_file):
        sys.stderr.write("error: no such file: '%s'\n" % opt.sarif_file)
        return 1

    findings = load_findings(opt.sarif_file)

    if opt.json_output:
        json.dump(findings, sys.stdout, indent=2)
        sys.stdout.write('\n')
        return 0

    if not findings:
        print('No findings.')
        return 0

    print('%d finding(s):' % len(findings))
    for finding in findings:
        location = finding['file'] or '<unknown>'
        if finding['line']:
            location += ':%d' % finding['line']
        print('  %s: %s: %s: %s' % (location, finding['level'], finding['rule'],
                                    finding['message']))
    return 0


if __name__ == '__main__':
    sys.exit(main())
