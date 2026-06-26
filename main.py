import requests
import time
import sys

# ==========================================
# Masukkan token bot Telegram Anda di bawah ini
# ==========================================
TOKEN = "8588164039:AAHhAYKG69077Ekp_-gqRVeOkucQPt_4X6w"

BASE_URL = f"https://api.telegram.org/bot{TOKEN}"

def check_token():
    """Mengecek apakah token bot valid."""
    print("Memeriksa token bot...")
    url = f"{BASE_URL}/getMe"
    
    try:
        response = requests.get(url)
        data = response.json()
        
        if data.get("ok"):
            bot_info = data["result"]
            print("✅ Token Valid!")
            print(f"🔹 Nama Bot     : {bot_info.get('first_name')}")
            print(f"🔹 Username Bot : @{bot_info.get('username')}")
            print(f"🔹 ID Bot       : {bot_info.get('id')}")
            return True
        else:
            print("❌ Token tidak valid!")
            print(f"Pesan error: {data.get('description')}")
            return False
            
    except requests.exceptions.RequestException as e:
        print(f"❌ Gagal terhubung ke Telegram API. Error: {e}")
        return False

def listen_for_messages():
    """Mendengarkan pesan yang masuk dan membalasnya (Echo)."""
    print("\n⏳ Menunggu pesan masuk dari Telegram... (Tekan Ctrl+C untuk berhenti)")
    offset = 0
    
    while True:
        try:
            # Long polling untuk mengambil pesan baru
            url = f"{BASE_URL}/getUpdates"
            params = {"offset": offset, "timeout": 30}
            response = requests.get(url, params=params, timeout=35)
            data = response.json()
            
            if data.get("ok"):
                for update in data["result"]:
                    # Update offset agar pesan ini tidak diproses lagi
                    offset = update["update_id"] + 1
                    
                    if "message" in update and "text" in update["message"]:
                        message = update["message"]
                        chat_id = message["chat"]["id"]
                        text = message["text"]
                        sender = message["from"].get("first_name", "User")
                        
                        print(f"📥 Pesan diterima dari {sender} (ID: {chat_id}): {text}")
                        
                        # Balas pesan (Echo)
                        reply_text = f"Halo bowo, ini pesan balasan otomatis. Pesan Anda: '{text}'"
                        reply_url = f"{BASE_URL}/sendMessage"
                        requests.post(reply_url, json={"chat_id": chat_id, "text": reply_text})
                        print("📤 Balasan terkirim.")
            
        except KeyboardInterrupt:
            print("\n🛑 Berhenti mendengarkan pesan.")
            sys.exit(0)
        except requests.exceptions.Timeout:
            # Timeout biasa terjadi saat long polling tidak ada pesan baru
            continue
        except Exception as e:
            print(f"\n⚠️ Terjadi error: {e}")
            time.sleep(3)

if __name__ == "__main__":
    print("=== PROGRAM TEST BOT TELEGRAM ===")
    
    if TOKEN == "MASUKKAN_TOKEN_BOT_ANDA_DI_SINI" or TOKEN == "":
        print("⚠️ PERHATIAN:")
        print("Anda belum memasukkan token bot!")
        print("Silakan buka file main.py dan ubah nilai variabel TOKEN dengan token dari @BotFather.")
        sys.exit(1)
        
    if check_token():
        listen_for_messages()