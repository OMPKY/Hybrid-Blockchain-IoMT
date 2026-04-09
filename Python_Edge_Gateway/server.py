from flask import Flask, request, jsonify
import requests
import datetime

app = Flask(__name__)

# --- PINATA IPFS CREDENTIALS ---
PINATA_API_KEY = "545dcb9eeba5b7270789"
PINATA_API_SECRET = "bf418e8a512aab02d6926cb0fcde620cdee54368011a5e9aa27bc6085e2018aa"
PINATA_URL = "https://api.pinata.cloud/pinning/pinJSONToIPFS"

# --- Trust Management & Batching ---
device_trust_scores = {"ESP8266_Node_1": 100}

# This "basket" will hold our readings until it is full
data_batch = []
BATCH_LIMIT = 5 # Uploads to IPFS only after collecting 5 healthy readings

@app.route('/api/healthdata', methods=['POST'])
def receive_health_data():
    global data_batch # Tell Python we are using the global basket

    try:
        data = request.get_json()
        
        # --- 1. NEW SECURITY LAYER: AUTHENTICATION (Anti-Spoofing) ---
        token = data.get('auth_token')
        if token != "Secure_IoMT_Pass_2026":
            print("\n[SECURITY ALERT] HACK ATTEMPT BLOCKED: Invalid or missing Auth Token!")
            return jsonify({"error": "Unauthorized access"}), 401
            
        # --- 2. EXTRACT DATA (Now including DHT11) ---
        device_id = data.get('device_id')
        heart_rate = int(data.get('heart_rate'))
        spo2 = int(data.get('spo2'))
        temperature = float(data.get('temperature')) 
        humidity = float(data.get('humidity'))       
        
        # --- 3. SECURITY CHECK (Immediate) ---
        current_trust = device_trust_scores.get(device_id, 100)
        if current_trust <= 50:
            print(f"\n[BLOCKED] ALERT: {device_id} is BLOCKED. Data dropped.")
            return jsonify({"error": "Device untrusted"}), 403

        # --- 4. ANOMALY DETECTION (Updated with Fever logic) ---
        is_anomaly = False
        # If HR is impossible, Oxygen is low, or Temp is above 38.0C (Fever) or below 35.0C
        if heart_rate == 0 or heart_rate > 150 or spo2 < 90 or temperature > 38.0 or temperature < 35.0:
            is_anomaly = True

        # --- 5. APPLY RULES & BATCH DATA ---
        if is_anomaly:
            device_trust_scores[device_id] -= 10
            print(f"\n[ANOMALY] Bad Data. Trust dropped to {device_trust_scores[device_id]}/100")
            print(f"    Data - HR: {heart_rate}, SpO2: {spo2}%, Temp: {temperature}C")
        else:
            # Data is good! Add it to the basket.
            data_batch.append({
                "temperature": temperature,
                "humidity": humidity,
                "heart_rate": heart_rate,
                "spo2": spo2,
                "timestamp": str(datetime.datetime.now())
            })
            
            print(f"[+] Valid data added. (Batch size: {len(data_batch)}/{BATCH_LIMIT}) | Temp: {temperature}C, HR: {heart_rate} BPM")

            # --- 6. UPLOAD BATCH TO IPFS (Only when full) ---
            if len(data_batch) >= BATCH_LIMIT:
                print("\n[BATCH FULL] Uploading 5 records to IPFS as a single file...")
                
                ipfs_payload = {
                    "pinataContent": {
                        "device_id": device_id,
                        "trust_score": device_trust_scores[device_id],
                        "medical_records": data_batch # Upload the whole array
                    },
                    "pinataMetadata": {
                        "name": f"Patient_Batch_{datetime.datetime.now().strftime('%H%M%S')}"
                    }
                }
                
                headers = {
                    "pinata_api_key": PINATA_API_KEY,
                    "pinata_secret_api_key": PINATA_API_SECRET,
                    "Content-Type": "application/json"
                }
                
                try:
                    ipfs_response = requests.post(PINATA_URL, json=ipfs_payload, headers=headers)
                    if ipfs_response.status_code == 200:
                        ipfs_hash = ipfs_response.json()["IpfsHash"]
                        print(f"[SUCCESS] Batch pinned to IPFS.")
                        print(f"[IPFS HASH] CID: {ipfs_hash}\n")
                    else:
                        print(f"[ERROR] IPFS Upload Failed: {ipfs_response.text}")
                except Exception as e:
                    print(f"[ERROR] Connection Error: {e}")
                
                # Empty the basket to start collecting the next batch!
                data_batch = []

        return jsonify({"message": "Data processed"}), 200

    except Exception as e:
        print(f"Error: {e}")
        return jsonify({"error": "Bad request"}), 400

if __name__ == '__main__':
    print("Starting SECURE Edge Gateway Server...")
    print(f"Batching set to: {BATCH_LIMIT} readings per IPFS upload.")
    app.run(host='0.0.0.0', port=5000)