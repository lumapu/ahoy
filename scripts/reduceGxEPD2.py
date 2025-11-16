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

    # Pfad mit os.path.join() für Windows/Linux-Kompatibilität
    lib_path = os.path.join('.pio', 'libdeps', env['PIOENV'], libName)

    if not os.path.exists(lib_path):
        print(f"Path '{lib_path}' does not exist")
        return

    src_path = os.path.join(lib_path, 'src')
    if not os.path.exists(src_path):
        print(f"Source path '{src_path}' does not exist")
        return

    os.chdir(src_path)

    # EPD-Verzeichnis
    epd_dir = 'epd'
    if not os.path.isdir(epd_dir):
        print(f"EPD directory not found in {os.getcwd()}")
        os.chdir(start)
        return

    # Dateien mit plattformübergreifendem Pfad sammeln
    files = []
    for ext in ['*.h', '*.cpp']:
        pattern = os.path.join(epd_dir, ext)
        files.extend(glob.glob(pattern))

    # Explizite Liste der zu BEHALTENDEN Dateien (normalisierte Pfade)
    keep_files = {
        os.path.join('epd', 'GxEPD2_150_BN.cpp'),
        os.path.join('epd', 'GxEPD2_150_BN.h'),
        os.path.join('epd', 'GxEPD2_154.cpp'),
        os.path.join('epd', 'GxEPD2_154.h'),
        os.path.join('epd', 'GxEPD2_154_D67.cpp'),
        os.path.join('epd', 'GxEPD2_154_D67.h'),
        os.path.join('epd', 'GxEPD2_154_M09.cpp'),
        os.path.join('epd', 'GxEPD2_154_M09.h'),
        os.path.join('epd', 'GxEPD2_370_TC1.cpp'),
        os.path.join('epd', 'GxEPD2_370_TC1.h'),
        os.path.join('epd', 'GxEPD2_420.cpp'),
        os.path.join('epd', 'GxEPD2_420.h')
    }

    # Pfade normalisieren für Vergleich (wichtig für Windows!)
    keep_files_normalized = {os.path.normpath(f) for f in keep_files}

    for f in files:
        f_normalized = os.path.normpath(f)
        if f_normalized not in keep_files_normalized:
            try:
                os.remove(f)
                print(f"Removed: {f}")
            except Exception as e:
                print(f"Error removing {f}: {e}")
        else:
            print(f"Keeping: {f}")

    # Verzeichnisse entfernen
    dirs_to_remove = [
        "epd3c", "epd4c", "epd7c", "gdeq", "gdey", "gdem",
        "gdem3c", "gdeq3c", "gdey3c", "it8951", "other"
    ]

    for dir_name in dirs_to_remove:
        rmDirWithFiles(dir_name)

    os.chdir(start)


clean("GxEPD2")