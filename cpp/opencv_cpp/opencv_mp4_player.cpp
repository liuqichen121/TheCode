#include<opencv2/opencv.hpp>

using namespace std;

int main(){

    cv::namedWindow("video",cv::WINDOW_NORMAL);

    cv::VideoCapture cap = cv::VideoCapture("/home/liuqichen121/Downloads/若不是你突然闯进我生活.mp4");

    cv::Mat frame;
    while(cap.read(frame)){
        cv::imshow("video", frame);
        if(cv::waitKey(1) == 27){
            break;
        }
    }

    cap.release();
    cv::destroyAllWindows();

    return 0;
}