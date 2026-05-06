import os
import random
import numpy as np
from ultralytics import YOLO
from PIL import Image
import matplotlib.pyplot as plt
from sklearn.metrics import confusion_matrix, ConfusionMatrixDisplay

# --- SETTINGS ---
TEST_FOLDER = 'test/test'
NUMBER_OF_RANDOM_IMAGES_TO_SHOW = 2 # How many random images to show with their top-5 predictions
# -----------------

def run_evaluation():
    """
    Main function to load the model, evaluate the entire test set,
    create a confusion matrix, and show a few random examples.
    """
    print("🤖 Loading your trained model...")
    model = YOLO('best.pt')
    class_names = model.names
    
    print(f"📁 Evaluating all images in '{TEST_FOLDER}' folder. This might take a few minutes...")
    
    true_labels = []
    pred_labels = []
    
    # 1. Loop through every image in the test set to gather data
    # os.walk finds all subdirectories and files
    for subdir, _, files in os.walk(TEST_FOLDER):
        for file in files:
            if file.lower().endswith(('.png', '.jpg', '.jpeg')):
                image_path = os.path.join(subdir, file)
                
                # The true label is the name of the folder the image is in
                true_label_name = os.path.basename(subdir)
                
                # Find the class index for the true label
                true_label_index = -1
                for index, name in class_names.items():
                    if name == true_label_name:
                        true_label_index = index
                        break
                
                if true_label_index == -1:
                    continue # Skip if the folder name is not a valid class

                # Run prediction
                results = model.predict(image_path, verbose=False)
                
                # Get the top prediction's index
                pred_label_index = results[0].probs.top1
                
                true_labels.append(true_label_index)
                pred_labels.append(pred_label_index)

    if not true_labels:
        print("❌ Error: Could not find any valid images and labels in the test folder.")
        return

    print("\n✅ Evaluation complete!")
    print("📊 Generating Confusion Matrix...")
    
    # 2. Create and display the confusion matrix
    # Get the list of class names in the correct order for the plot
    display_labels = [class_names[i] for i in sorted(class_names.keys())]
    
    cm = confusion_matrix(true_labels, pred_labels, labels=sorted(class_names.keys()))
    
    # Create the plot. It might be large if you have many classes.
    fig, ax = plt.subplots(figsize=(20, 20)) # Increase size if labels overlap
    disp = ConfusionMatrixDisplay(confusion_matrix=cm, display_labels=display_labels)
    disp.plot(ax=ax, xticks_rotation='vertical', cmap='Blues')
    plt.title('Confusion Matrix', fontsize=20)
    plt.tight_layout()
    plt.show()

    # 3. Show top-5 predictions for a few random images
    print("\n" + "="*50)
    print("🔍 Showing Top-5 predictions for a few random examples...")
    
    all_image_paths = [os.path.join(r, f) for r, _, fs in os.walk(TEST_FOLDER) for f in fs]
    random_images = random.sample(all_image_paths, min(NUMBER_OF_RANDOM_IMAGES_TO_SHOW, len(all_image_paths)))
    
    for image_path in random_images:
        results = model.predict(image_path, verbose=False)
        result = results[0]
        
        top5_conf = result.probs.top5conf
        top5_idx = result.probs.top5

        print(f"\n--- Predictions for: {os.path.basename(image_path)} ---")
        for i in range(len(top5_idx)):
            print(f"  - {class_names[top5_idx[i]]}: {top5_conf[i]:.2%} confidence")

# Run the main function
run_evaluation()