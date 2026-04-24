# generate_audio.py
import asyncio
import edge_tts
import os
import subprocess
import json

# 从 wordlist.json 读取单词列表
def load_words():
    with open("data/wordlist.json", "r", encoding="utf-8") as f:
        wordlist = json.load(f)
    return [item["word"] for item in wordlist]

words = load_words()

# 创建音频文件夹
os.makedirs("audio", exist_ok=True)

async def generate_audio(word, temp_mp3):
    """生成美式英语发音（临时 MP3）"""
    communicate = edge_tts.Communicate(word, "en-US-GuyNeural")
    await communicate.save(temp_mp3)
    print(f"[OK] Generated MP3: {word}.mp3")

def convert_to_wav(mp3_file, wav_file):
    """使用 ffmpeg 转换 MP3 为 ESP32 兼容的 WAV 格式，并做音量归一化"""
    cmd = [
        "ffmpeg", "-y",
        "-i", mp3_file,
        "-ar", "16000",
        "-ac", "1",
        "-sample_fmt", "s16",
        "-af", "loudnorm=I=-16:TP=-1.5:LRA=11",
        wav_file
    ]
    
    result = subprocess.run(cmd, capture_output=True, text=True)
    
    if result.returncode == 0:
        print(f"[OK] Converted WAV: {os.path.basename(wav_file)}")
    else:
        print(f"[FAIL] Conversion failed: {result.stderr}")
        return False
    
    # 删除临时 MP3
    if os.path.exists(mp3_file):
        os.remove(mp3_file)
    
    return True

async def main():
    print("Starting audio generation...\n")
    
    # 检查 ffmpeg 是否安装
    try:
        subprocess.run(["ffmpeg", "-version"], capture_output=True, check=True)
    except FileNotFoundError:
        print("Error: ffmpeg not found")
        print("Please install ffmpeg:")
        print("   Windows: winget install ffmpeg")
        print("   Or download: https://ffmpeg.org/download.html")
        return
    
    for word in words:
        temp_mp3 = f"data/{word}_temp.mp3"
        wav_file = f"data/{word}.wav"
        
        # 生成 MP3
        await generate_audio(word, temp_mp3)
        
        # 转换为 WAV
        convert_to_wav(temp_mp3, wav_file)
        
        await asyncio.sleep(0.5)
    
    print("\nAll audio files generated in data/ folder")
    print("Format: 16kHz mono 16-bit PCM WAV")
    print("Ready to upload to ESP32 SPIFFS")

if __name__ == "__main__":
    asyncio.run(main())