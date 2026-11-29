
#表示数据和预估值
Now_num = Estimate_num = 60.0

#表示当前数据的方差（初始时设大点）
Now_S_2 =  100.0*100.0

#过程噪声方差（模型准确、q小、取决于环境）
#如果要放轻预估的权重，需要增大q的值
q = 0.0001

#测量误差（标准差）（测量值的浮动情况、取决于设备）
#测量方差
r = 0.01

Estimate_S_2 = Now_S_2 + q

while True:
    
    z = (float)(input())
    
    Kn = ((Estimate_S_2) / (Estimate_S_2 + r))
    Now_num = Estimate_num + Kn * (z - Estimate_num)
    Now_S_2 = (1 - Kn) * Estimate_S_2
    
    Estimate_num = Now_num
    Estimate_S_2 = Now_S_2 + q
    
    print(Estimate_num,Kn,Now_S_2)

'''
P101

49.986
49.963
50.09
50.001
50.018
50.05
49.938
49.858
49.965
50.114

'''
