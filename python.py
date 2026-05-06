from ultralytics import YOLO

model2 = YOLO("best.pt")
temp2 = model2.names.values()

print(*temp2,sep="\n")