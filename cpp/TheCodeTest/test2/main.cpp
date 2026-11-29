#include"../include/liuqichen121.h"
#include"../include/TheMap.h"

const int N=1e2;
string s[N];

int main(){
    int n=ll_Read();
    for(int i=1;i<=n;i++){
        cin>>s[i];
    }
    int x=ll_Read(),y=ll_Read(),End_x=ll_Read(),End_y=ll_Read();
    printf(Get_The_End(s,x,y,End_x,End_y)?"Yes":"No");
    return 0;
}