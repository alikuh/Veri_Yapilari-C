#include <stdio.h>
int main()
{
    // Aynı veri türünden birçok değeri depolayabilen bir veri yapısıdır.

    // int yas[] = {21, 22, 25, 80, 55, 41};
    //  yas[8] = 29;
    //  printf("%d", sizeof(yas) / sizeof(yas[0]));

    // iki boyutlu dizi

    int matrix[3][3] = {{1, 2, 3},
                        {4, 5, 6},
                        {7, 8, 9}};

    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            printf("%d", matrix[i][j]);
        }
        printf("\n");
    }

    return 0;
}