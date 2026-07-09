from flask import Flask, request, jsonify, send_from_directory
from datetime import datetime
import json
import os

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
DEFAULT_WEB_DIST = os.path.abspath(os.path.join(BASE_DIR, "..", "web", "dist"))
WEB_DIST = os.environ.get("SMART_PLATE_WEB_DIST", DEFAULT_WEB_DIST)
UPLOAD_FILE = os.path.join(BASE_DIR, "uploads.jsonl")
DEBUG_UPLOAD = os.environ.get("DEBUG_UPLOAD") == "1"

app = Flask(__name__, static_folder=WEB_DIST, static_url_path="")
latest_record = None

SAMPLE_USER_AVOID_RULES = {
    "guest": [],
    "worker": ["洋葱", "炸", "肥肉", "奶油"],
    "elder": ["咸菜", "腊肉", "火腿", "培根", "酱菜", "泡菜", "高盐"],
}


def get_user_type(data):
    user_type = str(data.get("user_type", "guest")).strip().lower()
    return user_type if user_type in SAMPLE_USER_AVOID_RULES else "guest"


def collect_food_texts(data):
    texts = []
    for slot in data.get("slots", []):
        texts.append(str(slot.get("food_name", "")))
        texts.append(str(slot.get("food_name_utf8", "")))
        texts.append(json.dumps(slot, ensure_ascii=False))
    return texts


def build_food_feedback(data):
    user_type = get_user_type(data)
    avoid_words = SAMPLE_USER_AVOID_RULES[user_type]
    food_texts = collect_food_texts(data)
    matched = []

    for word in avoid_words:
        if any(word in text for text in food_texts):
            matched.append(word)

    if matched:
        return {
            "feedback_code": "FOOD_WARNING",
            "message": "当前菜品可能不适合该账号食用",
            "matched": matched,
            "user_type": user_type,
        }

    return {
        "feedback_code": "NONE",
        "message": "无明显饮食风险",
        "matched": [],
        "user_type": user_type,
    }


def feedback_response(feedback):
    body = {
        "ok": True,
        "feedback_code": feedback["feedback_code"],
        "message": feedback["message"],
    }
    if feedback["matched"]:
        body["matched"] = feedback["matched"]
    return jsonify(body)


@app.route("/upload", methods=["POST"])
def upload():
    global latest_record

    data = request.get_json(force=True, silent=True)
    if data is None:
        return jsonify({"ok": False, "message": "invalid json"}), 400

    received_at = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    feedback = build_food_feedback(data)

    if data.get("packet_type") == "allergy_check":
        print("\n========== 收到餐前检查 ==========")
        print("time:", received_at)
        print("client:", request.remote_addr)
        print("user_type:", feedback["user_type"])
        print("matched:", feedback["matched"])
        print("feedback:", feedback["feedback_code"])
        if DEBUG_UPLOAD:
            print(json.dumps(data, ensure_ascii=False, indent=2))
        print("==================================\n", flush=True)
        return feedback_response(feedback)

    latest_record = {
        "received_at": received_at,
        "client": request.remote_addr,
        "data": data,
        "feedback_code": feedback["feedback_code"],
        "message": feedback["message"],
        "matched": feedback["matched"],
        "user_type": feedback["user_type"],
    }

    print("\n========== 收到餐盘数据 ==========")
    print("time:", received_at)
    print("client:", request.remote_addr)
    print("user_type:", feedback["user_type"])
    print("matched:", feedback["matched"])
    print("feedback:", feedback["feedback_code"])
    if DEBUG_UPLOAD:
        print(json.dumps(data, ensure_ascii=False, indent=2))
    print("================================\n", flush=True)

    with open(UPLOAD_FILE, "a", encoding="utf-8") as f:
        f.write(json.dumps(latest_record, ensure_ascii=False) + "\n")

    return feedback_response(feedback)


@app.route("/api/latest", methods=["GET"])
def api_latest():
    global latest_record

    if latest_record is None and os.path.exists(UPLOAD_FILE):
        last = None
        with open(UPLOAD_FILE, "r", encoding="utf-8") as f:
            for line in f:
                if line.strip():
                    last = line.strip()
        if last:
            latest_record = json.loads(last)

    if latest_record is None:
        return jsonify({"ok": True, "record": None})

    return jsonify({
        "ok": True,
        "received_at": latest_record["received_at"],
        "client": latest_record["client"],
        "record": latest_record["data"],
        "feedback_code": latest_record.get("feedback_code", "NONE"),
        "message": latest_record.get("message", "无明显饮食风险"),
        "matched": latest_record.get("matched", []),
        "user_type": latest_record.get("user_type", get_user_type(latest_record["data"])),
    })


@app.route("/api/records", methods=["GET"])
def api_records():
    records = []
    if os.path.exists(UPLOAD_FILE):
        with open(UPLOAD_FILE, "r", encoding="utf-8") as f:
            for line in f:
                if line.strip():
                    records.append(json.loads(line))

    return jsonify({"ok": True, "records": records[-20:]})


@app.route("/", defaults={"path": ""}, methods=["GET"])
@app.route("/<path:path>", methods=["GET"])
def serve_web(path):
    if path and os.path.exists(os.path.join(WEB_DIST, path)):
        return send_from_directory(WEB_DIST, path)
    if not os.path.exists(os.path.join(WEB_DIST, "index.html")):
        return jsonify({
            "ok": False,
            "message": "web dist not found. Run `npm run build` in ../web or set SMART_PLATE_WEB_DIST.",
        }), 404
    return send_from_directory(WEB_DIST, "index.html")


if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000)
