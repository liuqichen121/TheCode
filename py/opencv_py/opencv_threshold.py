
#阈值(非黑即白)

import cv2

gray = cv2.imread("bookpage.jpg",cv2.IMREAD_GRAYSCALE)
#(图像，阈值，最大灰度，*)
ret,binary = cv2.threshold(gray,100,255,cv2.THRESH_BINARY)
#自动阈值（图像，最大灰度，*，*，像素快大小，*）
binary_adaptive = cv2.adaptiveThreshold(gray,255,cv2.ADAPTIVE_THRESH_GAUSSIAN_C,cv2.THRESH_BINARY,115,1)
#大金算法，自动计算恰当的阈值
ret1,binary_otsu = cv2.threshold(gray,0,255,cv2.THRESH_BINARY+cv2.THRESH_OTSU)

cv2.imshow("gray",gray)
cv2.imshow("binary",binary)
cv2.imshow("binary_adaptive",binary_adaptive)
cv2.imshow("binary_otsu",binary_otsu)

cv2.waitKey()