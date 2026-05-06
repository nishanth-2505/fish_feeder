from flask import Flask, request, jsonify
from flask_cors import CORS
from ultralytics import YOLO
import base64
from PIL import Image
import io
import torch

app = Flask(__name__)
CORS(app)

# Load the YOLOv8 classification model
model = YOLO("best.pt")  # Make sure this model is in the same folder

@app.route('/predict', methods=['POST'])
def predict():
    try:
        data = request.get_json()
        if 'image' not in data:
            return jsonify({"error": "No image data provided"}), 400

        image_data = data['image']
        header, encoded = image_data.split(",", 1)
        img_bytes = base64.b64decode(encoded)
        img = Image.open(io.BytesIO(img_bytes)).convert("RGB")

        # Run inference
        results = model(img)

        if results and results[0].probs is not None:
            probs = results[0].probs
            top_index = int(probs.top1)
            top_label = model.names[top_index]
            confidence = float(probs.data[top_index])

            return jsonify({
                "prediction": top_label,
                "confidence": f"{confidence:.2f}"
            })
        else:
            return jsonify({"error": "No prediction returned by model"}), 500

    except Exception as e:
        print("Prediction error:", str(e))
        return jsonify({"error": "Prediction failed"}), 500

if __name__ == '__main__':
    app.run(debug=True)
