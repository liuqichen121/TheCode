#include<opencv2/opencv.hpp>

using namespace cv;
using namespace std;

int main(){

    Mat image;
    int flag = 0;//0灰度1彩色
    image = imread("/home/liuqichen121/TheCode/py/opencv.png",flag);

    if(image.empty()){
        printf("Not found pic!\n");
        return -1;
    }

    namedWindow("Display window", WINDOW_AUTOSIZE);
    imshow("Display window", image);

    auto key = waitKey();

    if(key & 0xff == int('q'))
        cout<<"Key"<<endl;

    return 0;
}