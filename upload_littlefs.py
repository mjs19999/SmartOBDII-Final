# upload_littlefs.py
Import("env")
env.Replace(UPLOADCMD="$UPLOADER --chip esp32s3 --port $UPLOAD_PORT --baud $UPLOAD_SPEED "
            "write_flash 0x290000 $SOURCE")