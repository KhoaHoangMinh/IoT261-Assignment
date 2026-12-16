from flask import Flask, request, jsonify
import joblib
import numpy as np

app = Flask(__name__)
model = joblib.load("iso_forest.joblib")

@app.route("/predict", methods=["POST"])
def predict():
    data = request.get_json()
    temp = float(data.get("temperature", 0))
    humi = float(data.get("humidity", 0))

    X = np.array([[temp, humi]])
    # decision_function: càng âm càng bất thường; predict: -1 là bất thường, 1 là bình thường
    score = float(model.decision_function(X)[0])
    is_anomaly = bool(model.predict(X)[0] == -1)

    return jsonify({
        "temperature": temp,
        "humidity": humi,
        "anomaly_score": round(score, 4),
        "is_anomaly": is_anomaly
    })

if __name__ == "__main__":
    app.run(host="127.0.0.1", port=5000)