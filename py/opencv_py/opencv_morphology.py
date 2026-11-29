
#形态学算法

import cv2
import numpy as np

gray = cv2.imread("opencv.png",cv2.IMREAD_GRAYSCALE)

#反向阈值
_,binary = cv2.threshold(gray,200,255,cv2.THRESH_BINARY_INV)
kernal = np.ones((5,5),np.uint8)

#腐蚀
erosion = cv2.erode(binary,kernal)
#膨胀
dilation = cv2.dilate(binary,kernal)

cv2.imshow("binary",binary)
cv2.imshow("erosion",erosion)
cv2.imshow("dilation",dilation)

cv2.waitKey()