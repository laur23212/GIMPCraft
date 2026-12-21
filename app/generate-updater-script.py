#!/usr/bin/env python3

"""Turns the script which installs updates into a C array.

Usage: generate-updater-script.py SCRIPT HEADER
"""

import sys

with open(sys.argv[1], encoding='ascii') as script:
    data = script.read().replace('\n', '\r\n').encode('ascii')

with open(sys.argv[2], 'w', encoding='ascii') as header:
    header.write('static const unsigned char gimp_updater_script[] =\n{\n')
    for i in range(0, len(data), 16):
        header.write('  ' + ' '.join(f'{byte},' for byte in data[i:i + 16]) + '\n')
    header.write('};\n')
