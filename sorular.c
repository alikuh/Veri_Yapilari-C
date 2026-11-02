#include <stdio.h>

int main()
{

    // 1. soru
    for (int i = 1; i <= 3; i++)
    {
        for (int j = 1; j <= 2; j++)
        {
            printf("%d%d ", i, j);
        }
    }

    // 2.soru
    for (int i = 1; i <= 4; i++)
    {
        for (int j = 1; j <= i; j++)
        {
            printf("*");
        }
        printf("\n");
    }

    // 3. soru
    int sayac = 0;
    for (int i = 0; i < 5; i++)
    {
        for (int j = i; j < 5; j++)
        {
            sayac++;
        }
    }
    printf("%d", sayac);

    // 4.soru
    for (int i = 1; i <= 4; i++)
    {
        for (int j = 1; j <= 4; j++)
        {
            if (j == i)
                continue;
            printf("%d", j);
        }
        printf("\n");
    }

    // 5.soru
    for (int i = 1; i <= 3; i++)
    {
        for (int j = 1; j <= 5; j++)
        {
            if (j > i)
                break;
            printf("%d ", i * j);
        }
        printf("\n");
    }

    // 6.soru
    int toplam = 0;
    for (int i = 1; i <= 3; i++)
    {
        for (int j = i; j > 0; j--)
        {
            toplam += j;
        }
    }
    printf("%d", toplam);

    // 7.soru
    int i, j;
    for (i = 0; i < 3; i++)
        for (j = 0; j < i; j++)
            printf("%d", i + j);

    // MATRİS SORULARI
    // 1.soru
    int m[3][3] = {
        {1, 2, 3},
        {4, 5, 6},
        {7, 8, 9}};

    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
            printf("%d ", m[i][j]);
        printf("\n");
    }
    m[0][0] m[0][1] m[0][2] 1 2 3 m[1][0] m[1][1] m[1][2] = 4 5 6 m[2][0] m[2][1] m[2][2] 7 8 9

        for (j = 0; j < 3; j++)
    {
        for (i = 0; i < 3; i++)
            printf("%d ", m[i][j]);
        1 4 7 2 5 8 3 6 9 printf("\n");
    }

    for (i = 2; i >= 0; i--)
        2 1 0
        {
            for (j = 2; j >= 0; j--)
                2 1 0 printf("%d ", m[i][j]);
            printf("\n");
        }

    int m[3][3] = {
        {1, 2, 3},
        {4, 5, 6},
        {7, 8, 9}};
    int toplam;
    for (i = 0; i < 3; i++)
        0 1 2
        {
            toplam = 0;
            for (j = 0; j < 3; j++)
                0 1 2 toplam += m[i][j];
            printf("%d ", toplam);
            6 21 45
        }
    for (i = 0; i < 3; i++)
        0 1 2
        {
            for (j = 0; j < 3; j++)
                0 1 2
                {
                    if (i <= j)
                        printf("%d ", m[i][j]);
                    else
                        printf("0 ");
                }
            printf("\n");
        }
    1 2 3 0 5 6 0 0 9

        int a[3][3];
    for (i = 0; i < 3; i++)
        0 1 2 for (j = 0; j < 3; j++) 0 1 2 a[i][j] = i + j;
    0 1 2 1 2 3 2 3 4

        for (i = 0; i < 3; i++) 0 1 2
    {
        for (j = 0; j < 3; j++)
            0 1 2 printf("%d ", a[i][j]);
        printf("\n");
    }

    return 0;
}