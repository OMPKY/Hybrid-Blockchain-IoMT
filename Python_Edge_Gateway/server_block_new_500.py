from flask import Flask, request, jsonify
import requests
import datetime
import threading
import hashlib 
import traceback # NEW: To track exactly where the code crashes
from web3 import Web3

app = Flask(__name__)

# --- SECURITY: SHARED SECRET KEY ---
SECRET_KEY = "MySecretKey2026"

# ---  PINATA IPFS CREDENTIALS ---
PINATA_API_KEY = "545dcb9eeba5b7270789"
PINATA_API_SECRET = "bf418e8a512aab02d6926cb0fcde620cdee54368011a5e9aa27bc6085e2018aa"
PINATA_URL = "https://api.pinata.cloud/pinning/pinJSONToIPFS"

# ---  BLOCKCHAIN (WEB3) CONFIGURATION ---
BLOCKCHAIN_RPC_URL = "https://eth-sepolia.g.alchemy.com/v2/aYa3k3dKTnC3UwPEGazZw" 
CHAIN_ID = 11155111 
CONTRACT_ADDRESS = "0x0EF8CCEae4e7fEBB5A191e643D2133Db325950b6" 
WALLET_ADDRESS = "0x1F55F195E4921EA0f008E211fd1c1A4886C48262"
PRIVATE_KEY = "2bcf9df41e9dd54f27d74057c4cc1180696927773a7837aad87b5c1ff26f296a" 

CONTRACT_ABI = [
    {"anonymous": False, "inputs": [{"indexed": True, "internalType": "string", "name": "deviceId", "type": "string"}, {"indexed": False, "internalType": "string", "name": "ipfsHash", "type": "string"}, {"indexed": False, "internalType": "uint256", "name": "timestamp", "type": "uint256"}], "name": "RecordAdded", "type": "event"},
    {"inputs": [{"internalType": "string", "name": "_deviceId", "type": "string"}, {"internalType": "string", "name": "_ipfsHash", "type": "string"}], "name": "addRecord", "outputs": [], "stateMutability": "nonpayable", "type": "function"},
    {"inputs": [{"internalType": "string", "name": "_deviceId", "type": "string"}, {"internalType": "uint256", "name": "_index", "type": "uint256"}], "name": "getRecord", "outputs": [{"internalType": "string", "name": "", "type": "string"}, {"internalType": "string", "name": "", "type": "string"}, {"internalType": "uint256", "name": "", "type": "uint256"}], "stateMutability": "view", "type": "function"},
    {"inputs": [{"internalType": "string", "name": "_deviceId", "type": "string"}], "name": "getRecordCount", "outputs": [{"internalType": "uint256", "name": "", "type": "uint256"}], "stateMutability": "view", "type": "function"}
]

web3 = Web3(Web3.HTTPProvider(BLOCKCHAIN_RPC_URL))
if web3.is_connected():
    print("[SUCCESS] Connected to Sepolia Blockchain via Alchemy!")
    contract = web3.eth.contract(address=Web3.to_checksum_address(CONTRACT_ADDRESS), abi=CONTRACT_ABI)
else:
    print("[ERROR] Failed to connect to Blockchain. Check your RPC URL.")

# --- TRUST MANAGEMENT & BATCHING ---
device_trust_scores = {"ESP8266_Node_1": 100}
data_batch = []
BATCH_LIMIT = 5 
batch_lock = threading.Lock()

# --- SEND TO BLOCKCHAIN ---
def send_to_blockchain(device_id, ipfs_hash):
    try:
        print(f"[PENDING] Sending IPFS Hash to Blockchain for {device_id}...")
        nonce = web3.eth.get_transaction_count(WALLET_ADDRESS)
        tx = contract.functions.addRecord(device_id, ipfs_hash).build_transaction({
            'chainId': CHAIN_ID,
            'gas': 2000000, 
            'gasPrice': web3.eth.gas_price,
            'nonce': nonce,
        })
        signed_tx = web3.eth.account.sign_transaction(tx, private_key=PRIVATE_KEY)
        tx_hash = web3.eth.send_raw_transaction(signed_tx.raw_transaction) 
        tx_receipt = web3.eth.wait_for_transaction_receipt(tx_hash)
        print(f"[SUCCESS] Blockchain Transaction Successful! Block Number: {tx_receipt.blockNumber}")
        print(f"[INFO] Transaction Hash: {web3.to_hex(tx_hash)}")
    except Exception as e:
        print(f"[ERROR] Blockchain Transaction Failed: {e}")

@app.route('/api/healthdata', methods=['POST'])
def receive_health_data():
    global data_batch 
    
    print("\n--- NEW DATA RECEIVED FROM ESP8266 ---")
    
    try:
        # force=True makes Flask read the JSON even if headers are missing
        data = request.get_json(force=True) 
        
        if not data:
            print("[ERROR] JSON Payload is empty.")
            return jsonify({"error": "Empty data"}), 400
            
        print(f"Raw Data: {data}")
        
        # Extract Data
        device_id = data.get('device_id')
        received_signature = data.get('signature')
        temperature = float(data.get('temperature')) 
        humidity = float(data.get('humidity'))       
        heart_rate = int(data.get('heart_rate'))
        spo2 = int(data.get('spo2'))
        
        # --- SECURITY LAYER: CRYPTOGRAPHIC VERIFICATION ---
        t_str = f"{temperature:.2f}"
        h_str = f"{humidity:.2f}"
        hr_str = str(heart_rate)
        spo2_str = str(spo2)
        
        # Mix the received data with the server's secret key
        message_to_hash = f"{device_id}{t_str}{h_str}{hr_str}{spo2_str}{SECRET_KEY}"
        expected_signature = hashlib.sha1(message_to_hash.encode()).hexdigest()
        
        if received_signature != expected_signature:
            print("\n[SECURITY ALERT] HACK ATTEMPT BLOCKED: Invalid Digital Signature!")
            print(f"Expected: {expected_signature}")
            print(f"Got:      {received_signature}")
            return jsonify({"error": "Unauthorized access - Signature Mismatch"}), 401
            
        # --- 2. Security Check (Trust Score) ---
        current_trust = device_trust_scores.get(device_id, 100)
        if current_trust <= 50:
            print(f"\n[BLOCKED] ALERT: {device_id} is BLOCKED. Data dropped.")
            return jsonify({"error": "Device untrusted. Please reset trust score."}), 403

        # --- 3. Anomaly Detection ---
        is_anomaly = False
        if heart_rate == 0 or heart_rate > 150 or spo2 < 90 or temperature > 38.0 or temperature < 35.0:
            is_anomaly = True

        with batch_lock:
            if is_anomaly:
                device_trust_scores[device_id] -= 10
                print(f"\n[ANOMALY] Bad Data. Trust dropped to {device_trust_scores[device_id]}/100")
                print(f"    Data - HR: {heart_rate}, SpO2: {spo2}%, Temp: {temperature}C")
            else:
                data_batch.append({
                    "temperature": temperature,
                    "humidity": humidity,
                    "heart_rate": heart_rate,
                    "spo2": spo2,
                    "timestamp": str(datetime.datetime.now())
                })
                
                print(f"[+] Valid data added. (Batch size: {len(data_batch)}/{BATCH_LIMIT}) | Temp: {temperature}C, HR: {heart_rate} BPM")

                if len(data_batch) >= BATCH_LIMIT:
                    print("\n[BATCH FULL] Uploading records to IPFS...")
                    
                    records_to_upload = list(data_batch)
                    data_batch.clear() 
                    
                    ipfs_payload = {
                        "pinataContent": {
                            "device_id": device_id,
                            "trust_score": device_trust_scores[device_id],
                            "medical_records": records_to_upload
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
                            print(f"[SUCCESS] Batch pinned to IPFS. CID: {ipfs_hash}")
                            send_to_blockchain(device_id, ipfs_hash)
                        else:
                            print(f"[ERROR] IPFS Upload Failed: {ipfs_response.text}")
                    except Exception as e:
                        print(f"[ERROR] Connection Error: {e}")

        return jsonify({"message": "Data processed securely"}), 200

    except Exception as e:
        print(f"\n[FATAL ERROR] Python crashed here: {e}")
        traceback.print_exc() # Prints EXACTLY which line caused the 500 error
        return jsonify({"error": "Bad request"}), 500

@app.route('/api/reset_trust/<device_id>', methods=['GET'])
def reset_trust(device_id):
    device_trust_scores[device_id] = 100
    print(f"\n[SYSTEM] Trust score for {device_id} has been manually reset to 100.")
    return jsonify({"message": f"Trust score for {device_id} reset to 100. Device unblocked."}), 200

if __name__ == '__main__':
    print("==================================================")
    print(" Starting SECURE Edge Gateway Server... ")
    print(f" Batching set to: {BATCH_LIMIT} readings per IPFS/Blockchain upload.")
    print("==================================================")
    app.run(host='0.0.0.0', port=5000)