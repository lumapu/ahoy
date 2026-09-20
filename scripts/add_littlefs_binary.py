import os
import subprocess
import shutil
from SCons.Script import DefaultEnvironment

env = DefaultEnvironment() 

def build_littlefs(env):
    if os.path.isfile('data/settings.json') == False:
        return # nothing to do

    result = subprocess.run(["pio", "run", "--target", "buildfs", "--environment", env['PIOENV']])
    if result.returncode != 0:
        print("Error building LittleFS:")
        exit(1)
    else:
        print("LittleFS build successful")

def merge_bins(env):
    if os.path.isfile('data/settings.json') == False:
        return # nothing to do

    BOOTLOADER_OFFSET = 0x0000
    PARTITIONS_OFFSET = 0x8000
    FIRMWARE_OFFSET   = 0x10000

    if env['PIOENV'][:13] == "esp32_wroom32":
        BOOTLOADER_OFFSET = 0x1000

    # save current wd
    start = os.getcwd()
    print(f"directory: {start}")
    os.chdir('.pio/build/' + env['PIOENV'] + '/')
    
    files = os.listdir('.')
    print(f"Content of {os.getcwd()}: {files}")

    with open("bootloader.bin", "rb") as bootloader_file:
        bootloader_data = bootloader_file.read()

    with open("partitions.bin", "rb") as partitions_file:
        partitions_data = partitions_file.read()

    with open("firmware.bin", "rb") as firmware_file:
        firmware_data = firmware_file.read()

    with open("firmware.factory.bin", "wb") as merged_file:
        merged_file.write(b'\xFF' * BOOTLOADER_OFFSET)
        merged_file.write(bootloader_data)

        merged_file.write(b'\xFF' * (PARTITIONS_OFFSET - (BOOTLOADER_OFFSET + len(bootloader_data))))
        merged_file.write(partitions_data)

        merged_file.write(b'\xFF' * (FIRMWARE_OFFSET - (PARTITIONS_OFFSET + len(partitions_data))))
        merged_file.write(firmware_data)

    os.chdir(start)

def main(target, source, env):
    merge_bins(env)

def buildFactory(env):
    merge_bins(env)

# ensure that script is called once firmeware was compiled
env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", main)
