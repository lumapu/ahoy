import os
import subprocess
Import("env")

def resolveLibPath(libName):
    basePath = os.path.join('.pio', 'libdeps', env['PIOENV'])
    exactPath = os.path.join(basePath, libName)
    if os.path.exists(exactPath):
        return exactPath

    # Some PlatformIO sources use shortened folder names for GitHub URLs.
    if not os.path.exists(basePath):
        return exactPath

    candidates = []
    libNameLower = libName.lower()
    for entry in os.listdir(basePath):
        full = os.path.join(basePath, entry)
        if not os.path.isdir(full):
            continue

        entryLower = entry.lower()
        if entryLower.startswith(libNameLower) or libNameLower.startswith(entryLower):
            candidates.append(full)

    if candidates:
        return candidates[0]

    return exactPath

def isPatchApplied(libName, patchFile, signatureString=None):
    """
    Prüfe ob ein Patch bereits angewendet wurde.
    Wenn signatureString gegeben ist, suche nach diesem String in der Datei.
    Sonst nutze git apply --reverse --check
    """
    libPath = resolveLibPath(libName)

    if signatureString:
        # Suche nach einem eindeutigen String der nur im gepatchten Code vorkommt.
        # Python-basierte Suche ist plattformunabhaengig und vermeidet grep-Abhaengigkeit.
        try:
            for root, _, files in os.walk(libPath):
                for fileName in files:
                    filePath = os.path.join(root, fileName)
                    try:
                        with open(filePath, 'r', encoding='utf-8', errors='ignore') as f:
                            if signatureString in f.read():
                                return True
                    except OSError:
                        continue
        except OSError:
            pass

    # Fallback: git apply --reverse --check
    start = os.getcwd()
    os.chdir(libPath)
    process = subprocess.run(
        ['git', 'apply', '--ignore-whitespace', '--reverse', '--check', '../../../../' + patchFile],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL
    )
    os.chdir(start)
    return process.returncode == 0


def applyPatch(libName, patchFile, signatureString=None):
    """
    Wende einen Patch an, falls noch nicht geschehen.

    Args:
        libName: Name der Library (z.B. "GxEPD2")
        patchFile: Pfad zum Patch relativ zu /src (z.B. "../patches/xyz.patch")
        signatureString: Optionaler String der nur im gepatchten Code vorkommt
    """
    start = os.getcwd()

    libPath = resolveLibPath(libName)
    if not os.path.exists(libPath):
        print("path '" + libPath + "' does not exist")
        return

    # Prüfe ob bereits angewendet
    if isPatchApplied(libName, patchFile, signatureString):
        print('\'' + patchFile + '\' already applied')
        return

    # Patch anwenden
    os.chdir(libPath)
    process = subprocess.run(
        ['git', 'apply', '--ignore-whitespace', '../../../../' + patchFile],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True
    )

    if process.returncode == 0:
        print('\'' + patchFile + '\' applied')
    else:
        print('applying \'' + patchFile + '\' failed')
        if process.stderr:
            # Zeige ersten Teil der Fehlermeldung
            print('Error: ' + process.stderr.split('\n')[0])

    os.chdir(start)


# Patches anwenden
applyPatch("espMqttClient", "../patches/espMqttClientSemaphore.patch")

if (env['PIOENV'][:5] == "esp32") or (env['PIOENV'][:6] == "fusion"):
    # HAL-Patch mit Signatur-String (eindeutiger Marker aus dem Patch)
    applyPatch("GxEPD2", "../patches/GxEPD2_HAL.patch",
               signatureString="GxEPD2_HalInterface")

    # VLA-Fix-Patch mit Signatur-String (nur im gefixten Code)
    applyPatch("GxEPD2", "../patches/GxEPD2_VLA_fix.patch",
               signatureString="Use chunked writes with fixed-size buffer instead of VLA")

    applyPatch("RF24", "../patches/RF24_Hal.patch")
