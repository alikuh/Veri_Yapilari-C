#include <stdio.h>
int main()
{
    int satir;
    int sutun;
    char sembol;
    printf("Bir Satir Sayisi gir : ");
    scanf("%d", &satir);
    printf("\nBir Sutun Sayisi gir : ");
    scanf("%d", &sutun);
    scanf("%c");
    printf("\nBir Selmbol gir : ");
    scanf("%c", &sembol);

    for (int i = 1; i <= satir; i++)
    {
        for (int j = 1; j <= sutun; j++)
        {
            printf("%c", sembol);
        }
        printf("\n");
    }

    return 0;
}