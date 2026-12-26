"""Puts the version from src/version.hpp into the installer and the readme and makes the zip, named after it.
   package.py fill <folder>   the finished package as a folder         package.py zip <folder> <where>   and its zip          package.py test"""
import re, sys, os, shutil, zipfile
HERE = os.path.dirname(os.path.abspath(__file__)); T = open(os.path.join(HERE, 'src/version.hpp')).read(); N = [re.search(rf'#define SMOKE_{w} (\d+)', T)[1] for w in ('MAJOR', 'MINOR', 'PATCH')]; V = '.'.join(N if N[2] != '0' else N[:2])
FILLED = ('INSTALL.bat', 'UNINSTALL.bat', 'README.txt')
def filled(f): return open(os.path.join(HERE, 'package', f), 'rb').read().replace(b'@VERSION@', V.encode())
def fill(to, plugins=None):
    assert not os.path.exists(to), 'exists already: ' + to; shutil.copytree(os.path.join(HERE, 'package'), to)
    for f in FILLED: open(os.path.join(to, f), 'wb').write(filled(f))
    if plugins: [shutil.copyfile(os.path.join(plugins, f), os.path.join(to, 'files', f)) for f in ('Fluid Smoke Dynamics.asi', 'Fluid Smoke Dynamics Menu.asi')]
def test():
    for f in FILLED:
        t = open(os.path.join(HERE, 'package', f), 'rb').read(); d = filled(f); assert b'@VERSION@' not in d, f
        if f != 'UNINSTALL.bat': assert b'Fluid Smoke Dynamics @VERSION@' in t or b'FLUID SMOKE DYNAMICS @VERSION@' in t, f + ' does not name the version'
        assert not re.search(rb'(?i)fluid smoke dynamics \d', t), f + ' has a version number of its own'
    for f in ('src/module.cpp', 'menu/module.cpp'): assert not re.search(r'"\d+\.\d+\.\d+"', open(os.path.join(HERE, f), encoding='utf-8').read()), f + ' has a version number of its own'
    assert re.search(r'^## ' + re.escape(V) + r'\s', open(os.path.join(HERE, 'CHANGELOG.md'), encoding='utf-8').read(), re.M), 'the changelog does not know ' + V; print('ALL GOOD', V)
if __name__ == '__main__':
    if sys.argv[1] == 'test': test()
    elif sys.argv[1] == 'version': print(V)
    elif sys.argv[1] == 'fill': fill(sys.argv[2], *sys.argv[3:4])
    else:
        o = os.path.join(sys.argv[3], f'Fluid_Smoke_Dynamics_{V}.zip'); assert not os.path.exists(o), 'exists already'
        with zipfile.ZipFile(o, 'w', zipfile.ZIP_DEFLATED) as z:
            for d, _, fs in os.walk(sys.argv[2]):
                for f in fs: p = os.path.join(d, f); z.write(p, f'Fluid Smoke Dynamics {V}/' + os.path.relpath(p, sys.argv[2]).replace('\\', '/'))
        print(o, zipfile.ZipFile(o).testzip())
