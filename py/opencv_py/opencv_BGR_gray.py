
#BGR三色灰度图

import cv2

image = cv2.imread("opencv.png")

#
cv2.imshow("blue",image[:,:,0])
cv2.imshow("green",image[:,:,1])
cv2.imshow("red",image[:,:,2])

gray = cv2.cvtColor(image,cv2.COLOR_BGR2GRAY)

cv2.imshow("gray",gray)

cv2.waitKey()