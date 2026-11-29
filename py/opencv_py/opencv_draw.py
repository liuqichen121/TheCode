
#画图

import cv2
import numpy as np

image = np.zeros([300 ,300 ,3], dtype=np.uint8)

#画线
cv2.line(image,(100,200),(250,250),(255,0,0),2)

#画矩形
cv2.rectangle(image,(30,100),(60,150),(0,255,0),2)

#画圆
cv2.circle(image,(150,100),20,(0,0,255),3)

#打字（图，内容，起点，字体，放缩，颜色，粗细，线条类型）
cv2.putText(image,"Hello",(100,50),0,1,(255,255,255),2,1)

cv2.imshow("image",image)
cv2.waitKey()