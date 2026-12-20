import os
import subprocess
import glob
import shutil
Import("env")

def rmDirWithFiles(path):
    """Entfernt Verzeichnis mit allen Inhalten - plattformübergreifend"""
    if os.path.isdir(path):
        try:
            shutil.rmtree(path)
            print(f"Removed directory: {path}")
        except Exception as e:
            print(f"Error removing directory {path}: {e}")

def clean(libName):
    start = os.getcwd()

    if os.path.exists('.pio/libdeps/' + env['PIOENV'] + '/' + libName) == False:
        print("path '" + '.pio/libdeps/' + env['PIOENV'] + '/' + libName + "' does not exist")
        return

    os.chdir('.pio/libdeps/' + env['PIOENV'] + '/' + libName)
    os.chdir('src/')
    
    types = ('epd/*.h', 'epd/*.cpp', 'gdey/*.h', 'gdey/*.cpp')
    files = []
    for t in types:
        files.extend(glob.glob(t))

    # Explizite Liste der zu BEHALTENDEN Dateien
    keep_files = {
        'epd/GxEPD2_150_BN.cpp',
        'epd/GxEPD2_150_BN.h',
        'epd/GxEPD2_154.cpp',
        'epd/GxEPD2_154.h',
        'epd/GxEPD2_154_D67.cpp',
        'epd/GxEPD2_154_D67.h',
        'epd/GxEPD2_154_M09.cpp',
        'epd/GxEPD2_154_M09.h',
        'epd/GxEPD2_370_TC1.cpp',
        'epd/GxEPD2_370_TC1.h',
        'epd/GxEPD2_420.cpp',
        'epd/GxEPD2_420.h',
        'gdey/GxEPD2_579_GDEY0579T93.cpp',
        'gdey/GxEPD2_579_GDEY0579T93.h'
    }

    for f in files:
        f_norm = os.path.normpath(f)
        keep_norm = {os.path.normpath(k) for k in keep_files}
        if f_norm not in keep_norm:
            print(f"Removing: {f_norm}")
            os.remove(f)
        else:
            print(f"Keeping: {f_norm}")

    rmDirWithFiles("epd3c")
    rmDirWithFiles("epd4c")
    rmDirWithFiles("epd7c")
    rmDirWithFiles("gdeq")
    rmDirWithFiles("gdem")
    rmDirWithFiles("gdem3c")
    rmDirWithFiles("gdeq3c")
    rmDirWithFiles("gdey3c")
    rmDirWithFiles("it8951")
    rmDirWithFiles("other")

    os.chdir(start)

clean("GxEPD2")
