"""Audit the port's own labels without extracting proprietary text."""
import ast
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = root / 'src'
interface = (src / 'localization/interface.cpp').read_text(encoding='utf-8')
table = re.findall(r'\{("(?:[^"\\]|\\.)*"),("(?:[^"\\]|\\.)*")\}', interface)
translations = {}
for key, value in table:
    key, value = ast.literal_eval(key), ast.literal_eval(value)
    if not value or key in translations:
        raise ValueError(f'Empty or duplicate label {key}')
    if re.findall(r'%\w|\{\w+\}', key) != re.findall(r'%\w|\{\w+\}', value):
        raise ValueError(f'Parameter mismatch {key}')
    if not re.fullmatch(r"[A-Za-z0-9 ÁÉÍÓÚÑÜáéíóúñü¿¡!?.:,()'-]+", value):
        raise ValueError(f'Unsupported glyph in {value}')
    translations[key] = value

menu = (src / 'app/menu.cpp').read_text(encoding='utf-8')
menu += (src / 'app/video_settings.cpp').read_text(encoding='utf-8')
main = (src / 'app/main.cpp').read_text(encoding='utf-8')
labels = set(re.findall(r'tr\("([^"]+)"\)', menu))
labels.update(re.findall(r'menu->message\("([^"]+)"\)', main))
labels.add('AUTO')
missing = labels - translations.keys()
if missing:
    raise ValueError(f'Missing interface labels {sorted(missing)}')
print(f'{len(labels)} menu and error labels, {len(translations)} interface entries. '
      'Both binding profiles and the DOS directories are checked by localization_test.')
