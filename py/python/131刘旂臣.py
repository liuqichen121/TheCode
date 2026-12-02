from aip import AipOcr
from aip import AipSpeech

#班级学号姓名
Class = "新汽2601"
Number = "2600512131"
Name = "刘旂臣"

#设定API的ID、AK、SK
APP_ID = "124864602"
AK = "0O6sKQYPxz9yqXjmlOPrvPYC"
SK = "rjUL7vRct9NT3MoiEdwP8sm84YUjiBND"

#需要枚举的字典映射名
words = ["姓名","性别","公民身份号码","住址"]

#创建AI
AI_Ocr = AipOcr(APP_ID, AK, SK)#文本识别
AI_Spe = AipSpeech(APP_ID, AK, SK)#转语音输出

#读取图片
file = open("/home/liuqichen121/TheCode/py/python/身份证识别.jpeg","rb").read()

#对图片进行处理，得到返回信息
res = AI_Ocr.idcard(file, "front")

#取返回中字典"words_result"部分
result = res["words_result"]

#循环枚举
#同时输出需要的信息
ans = ""
for i in words:
    print(i+":", result[i]["words"])
    ans += result[i]["words"]

#输出处理好的字符串
print()
print("处理后的字符串:",ans)

#进行转语音操作
PRINTF = AI_Spe.synthesis(ans)

#保存至文件
open("身份证转语音.mp3","wb").write(PRINTF)
print("已保存至：身份证转语音.mp3")

#显示自己的班级学号姓名
print()
print(Class, Number, Name)
