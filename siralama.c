#include <stdio.h>

void duzenle(int array[], int size)
{
    for (int i = 0; i < size; i++)
    {
        for (int j = 0; j < size - i - 1; j++)
        {
            if (array[j] > array[j + 1])
            {
                int temp = array[j];
                array[j] = array[j + 1];
                array[j + 1] = temp;
            }
        }
    }
}
void yazdirArray(int array[], int size)
{
    for (int i = 0; i < size; i++)
    {
        printf("%d", array[i]);
    }
}

int main()
{
    int array[] = {6, 3, 0, 1, 8, 9, 2, 5};
    int size = sizeof(array) / sizeof(array[0]);

    duzenle(array, size);
    yazdirArray(array, size);

    return 0;
}