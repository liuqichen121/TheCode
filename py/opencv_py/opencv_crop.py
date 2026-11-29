
#裁图

import cv2

image = cv2.imread("opencv.png")

crop = image[10:200, 40:200]

cv2.imshow("crop",crop)
cv2.waitKey()
