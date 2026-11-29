#include"../include/TheMap.h"

struct node{
    int x,y;
};

bool _flag[31][31];
int DX[4]={0,1,0,-1},DY[4]={1,0,-1,0};

int N=30;

queue<node>q;

bool Get_The_End(string a[],int x_1,int y_1,int x_2,int y_2){
    for(int i=1;i<=N;i++){
        for(int j=1;j<=N;j++)
        _flag[i][j]=false;
    }
    q.push(node{x_1,y_1});
    _flag[x_1][y_1]=true;
    while(!q.empty()){
        node now=q.front();
        int x=now.x,y=now.y;
        q.pop();
        for(int i=0;i<4;i++){
            if(a[x+DX[i]][y+DY[i]]!='@'){
                _flag[x+DX[i]][y+DY[i]]=true;
                q.push(node{x+DX[i],y+DY[i]});
            }
        }
    }
    return _flag[x_2][y_2];
}