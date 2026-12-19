"""Scope check for the platform adapter and the saved parameter tree."""
from pathlib import Path
p=Path('src/Timing.cpp').read_text()
for denied in ('GetRawInputData(', 'GetRawInputBuffer(', 'GetAsyncKeyState(', 'GetKeyboardState(', 'CGEventGetIntegerValueField(', 'CGEventKeyboardGetUnicodeString(', 'SetWindowsHookEx', 'std::ofstream', 'std::cout', 'printf(', 'fopen(', 'send(', 'std::filesystem','std::fstream'):
    assert denied not in p,denied
assert 'CGEventSourceCounterForEventType' in p and 'WM_INPUT' in p
s=Path('src/Processor.cpp').read_text()
assert 'state.copyState().createXml()' in s
assert all(('ParameterID{"'+key+'"') not in s for key in ('link','keyboard','stamp','offset','calibration'))
print('PASS adapter API and parameter allow-scope regression checks')
for file in ['src/Learn.hpp','src/Profile.hpp','src/Separation.hpp','src/GRUWeights.hpp']:
    code=Path(file).read_text()
    assert not any(name in code for name in ['fstream','FILE','fopen','Logger','printf','ofstream','send(','socket(','KeyPress','VirtualKey','keyCode'])
assert 'learner' not in s[s.index('void Keyless::getStateInformation'):]
print('PASS Learn storage API and state source checks')
