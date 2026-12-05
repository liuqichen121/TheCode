#include<algorithm>
#include<iostream>
#include<string.h>
#include<stdio.h>
#include<string>
#include<vector>
#include<math.h>
#include<stack>
#include<queue>
#include<set>
#include<map>
using namespace std;

int len;

void dfs(int minn,int maxx,int ne,int siz){
    
    if(siz == 1){
        if(ne >= minn && ne <= maxx)
        len++;
        return;
    }

    for(int i = minn; i <= maxx; i++){
        if(ne - i >= minn)
        dfs(i, maxx, ne - i, siz-1);
    }
    
    return;
}

int main(){

    int n, maxx;

    scanf("%d%d", &n, &maxx);

    for(int i=1;i<=n;i++){
        len = 0;
        
        printf("dfs(%d, %d)", i, 3);
        dfs(0, maxx, i, 3);

        printf("\n%d\n",len);
    }
    return 0;
}