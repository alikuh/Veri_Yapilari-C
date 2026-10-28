#include <stdio.h>
int main()
{
    int age;
    char name[10];
    printf("Ismini gir: ");
    scanf("%s", name);
    printf("Yasinizi girin\n: ");
    scanf("%d", &age);
    printf("Merhaba %s ", name);
    printf("Yasiniz: %d\n", age);
    return 0;
}