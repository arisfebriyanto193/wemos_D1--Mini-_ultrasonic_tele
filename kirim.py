import requests

BASE_URL = "https://api.telegram.org/bot8588164039:AAHhAYKG69077Ekp_-gqRVeOkucQPt_4X6w"

def kirim_pesan(chat_id, text):
    url = f"{BASE_URL}/sendMessage"
    params = {"chat_id": chat_id, "text": text}
    response = requests.post(url, params=params)
    return response.json()

if __name__ == "__main__":
    # Menggunakan Chat ID dari user 'Amerta' yang terdeteksi sebelumnya
    hasil = kirim_pesan(8025486168, "Halo bowo")
    print("Response dari Telegram:")
    print(hasil)
