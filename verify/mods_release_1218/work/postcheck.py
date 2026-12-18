"""postcheck.py post.html: style and leak checks on the post (base64 stripped)."""
import re, sys
s = open(sys.argv[1], encoding='utf-8').read()
t = re.sub(r'base64,[A-Za-z0-9+/=]+', '', s)
for bad in ['\u2014', '\u2013', ';', '...', '\u2026', 'very ', 'really', 'significantly', '<a ', 'http', 'C:' + chr(92), 'Users' + chr(92), '192.168', 'style=', '<style']:
    print(repr(bad), t.count(bad))
print('imgs', s.count('<img'), 'captions', s.count('<p><i>'), 'h2', re.findall('<h2>(.*?)</h2>', s))
