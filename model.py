import cv2
from ultralytics import YOLO

# Load YOLOv8 classification model
model = YOLO("best.pt")  # 🔁 Replace with your model path (e.g., fish_breed.pt)

# Start webcam
cap = cv2.VideoCapture(0)
print("📸 Press SPACE to capture | ESC to exit")

while True:
    ret, frame = cap.read()
    if not ret:
        print("❌ Failed to grab frame")
        break

    cv2.imshow("Fish Detector", frame)
    key = cv2.waitKey(1)

    if key == 27:  # ESC to exit
        break

    if key == 32:  # SPACE to capture
        print("⏳ Capturing and sending to model...")
        
        # Convert BGR to RGB as YOLO expects RGB input
        rgb_frame = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)

        # Run inference (classification)
        results = model(rgb_frame)

        # Access classification probabilities
        if results and hasattr(results[0], "probs") and results[0].probs is not None:
            top1_idx = int(results[0].probs.top1)
            top1_label = model.names[top1_idx]
            print(f"✅ Detected Fish Breed: {top1_label}")
        else:
            print("❌ No fish breed detected")

cap.release()
cv2.destroyAllWindows()
