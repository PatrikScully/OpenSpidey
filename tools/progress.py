"""Count the function tags in src/ and print the state of the decompilation."""
from pathlib import Path
import re

SOURCE = Path(__file__).resolve().parent.parent / 'src'
TAGS = ('Ok', 'NotOk', 'SMALLTODO', 'MEDIUMTODO', 'BIGTODO', 'Matching')

text = '\n'.join(path.read_text(encoding='latin-1') for path in sorted(SOURCE.glob('*.cpp')))
count = {tag: len(re.findall(r'^\s*//\s*@%s\s*$' % tag, text, re.MULTILINE)) for tag in TAGS}
stubs = count['SMALLTODO'] + count['MEDIUMTODO'] + count['BIGTODO']
total = count['Ok'] + count['NotOk'] + stubs


def line(label, number):
    print('%-34s %5d  %5.1f%%' % (label, number, 100.0 * number / total))


line('Game functions', total)
line('Equivalent (@Ok)', count['Ok'])
line('  same instructions (@Matching)', count['Matching'])
line('Different (@NotOk)', count['NotOk'])
line('Stubs', stubs)
