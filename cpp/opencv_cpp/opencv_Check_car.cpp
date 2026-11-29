#include<opencv2/opencv.hpp>

//project1:数车

using namespace std;

int main(){

    cv::namedWindow("WindowForRoad",cv::WINDOW_NORMAL);//创建窗口
    cv::imshow("WindowForRoad",0);
    /*设定窗口大小（默认适应图片大小）*///resizeWindows();
    
    cv::imread()

    cv::waitKey();
    cv::destroyAllWindows();//释放所有窗口

    return 0;
}