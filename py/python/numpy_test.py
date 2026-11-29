
import numpy as np

"""
A = np.array([[1,2,3],
              [4,5,6],
              [7,8,9]])

B1 = np.array([[1,2,3],
               [2,3,4],
               [7,8,9]])

B2 = np.array([[1,2,3],
               [2,2,2],
               [7,8,9]])

det_A = np.linalg.det(A)
det_B1 = np.linalg.det(B1)
det_B2 = np.linalg.det(B2)

print("A:",A)
print("B1:",B1)
print("B2:",B2)

print("det(A):",det_A)
print("det(B1):",det_B1)
print("det(B2):",det_B2)
print("det(B1)+det(B2):",det_B1+det_B2)
"""

A = np.array([[1],
              [2],
              [3]])

B = np.array([([1, 2, 3]),
              ([2, 3, 4]),
              ([7, 8, 9])])

print(A)

#矩阵转置
print(np.transpose(A))

print(np.transpose(B))



#矩阵乘法
print(np.transpose(A) @ B)



#shape数组分配
print(A.shape)

A.ravel()
print(A)

A.reshape(3,1)
print(A)



#矩阵顺序相接
print(np.append(A,B))

#矩阵插入
print(np.insert(A,1,0))

#矩阵删除
print(np.delete(A,1))



#矩阵合并
#垂直方向合并
print(np.vstack((np.transpose(A),B)))
print(np.concatenate((np.transpose(A),B), axis = 0))
#水平方向合并
print(np.hstack((A,B)))
print(np.concatenate((A,B), axis = 1))




#矩阵分割
C = np.hstack((A,B))
print(C)
#竖直方向分割
print(np.vsplit(C,3))
print(np.split(C,3,axis = 0))
#水平
print(np.hsplit(C,2))
print(np.split(C,2,axis = 1))
