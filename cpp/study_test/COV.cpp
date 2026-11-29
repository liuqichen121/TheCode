#include <iostream>
#include <stdio.h>
using namespace std;

const int N = 1e2;

double a[N];

double E(int n, double x[])
{

    double sum = 0;

    for (int i = 1; i <= n; i++)
        sum += x[i];

    return sum / n;
}

double E2(int n, double x[])
{

    double sum = 0;

    for (int i = 1; i <= n; i++)
        sum += x[i] * x[i];

    return sum / n;
}

double V(int n, double x[])
{
    int Epr = E(n, x);
    return E2(n, x) - Epr * Epr;
}

double COV(int n, double x[], int m, double y[])
{
    E(n, x) * E(m, y) -;
}

int main()
{

    int n;
    scanf("%d", &n);

    for (int i = 1; i <= n; i++)
        scanf("%d", &a[i]);

    return 0;
}