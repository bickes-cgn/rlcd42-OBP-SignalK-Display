#!/usr/bin/env python3
"""Converts web/index.html into src/web_index.h (run after editing the web page)."""
import os
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
html = open(os.path.join(root, 'web', 'index.html'), encoding='utf-8').read()
assert ')HTML"' not in html
with open(os.path.join(root, 'src', 'web_index.h'), 'w', encoding='utf-8') as f:
    f.write('// generated from web/index.html by tools/embed_html.py - do not edit\n#pragma once\n#include <Arduino.h>\n')
    f.write('static const char INDEX_HTML[] PROGMEM = R"HTML(' + html + ')HTML";\n')
print('src/web_index.h written,', len(html), 'bytes')
