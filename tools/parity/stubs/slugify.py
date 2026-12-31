# Hand-written stand-in for python-slugify + Unidecode: Latin only.
import re, unicodedata as u
X={'Ø':'O','ø':'o','ß':'ss','Æ':'AE','æ':'ae','ł':'l','Ł':'L','’':"'",'–':'-','—':'--'}
def slugify(t, regex_pattern=None):
    t=re.sub(r"'+",'-',t); t=u.normalize('NFKD',t)
    t=''.join('' if u.combining(c) else (c if ord(c)<128 else X.get(c,'')) for c in t)
    t=t.replace('&amp;','&'); t=t.lower(); t=re.sub(r"'+",'',t); t=re.sub(r'(?<=\d),(?=\d)','',t)
    t=re.sub(regex_pattern,'-',t); return re.sub('-{2,}','-',t).strip('-')
