# Chaque texte du code est traduit, chaque traduction sert, et les {} correspondent.
import re, glob, sys
LIT = r'"((?:[^"\\]|\\.)*)"'
table = re.findall(r'\{' + ', '.join([LIT] * 3) + r'\}', open('source/core/lang.cpp').read())
bad = [f'{{}} differents : {t[0]}' for t in table if len({x.count('{}') for x in t}) > 1 or not all(t)]
keys = [t[0] for t in table]
bad += [f'en double : {k}' for k in set(keys) if keys.count(k) > 1]
used = set()
for f in glob.glob('source/**/*.[ch]pp', recursive=True):
    s = open(f).read()
    s = re.sub(r'//.*', '', s) if not f.endswith('lang.cpp') else 'trf("« {} »"'
    calls = re.findall(r'\b(?:trf?|fail)\(' + LIT, s)
    for a, b in re.findall(r'\btrn\([^"]*' + LIT + ', ' + LIT, s): calls += [a, b]
    used |= set(calls)
    # Texte français oublié : une chaîne accentuée ou une phrase hors de tr().
    rest = re.sub(r'\btrn\([^"]*' + LIT + ', ' + LIT + r'|\b(?:trf?|fail)\(' + LIT, '', s)
    bad += [f'non traduit dans {f} : {x}' for x in re.findall(LIT, rest) if re.search(r'[À-ÿ«]|[a-z]{3,} [a-z]', x)]
bad += [f'sans traduction : {k}' for k in used - set(keys)] + [f'inutile : {k}' for k in set(keys) - used]
print('\n'.join('ECHEC   ' + b for b in bad) or f'OK      {len(keys)} textes en 3 langues')
sys.exit(bool(bad))
