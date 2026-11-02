#include <stdio.h>
#include <string.h>

struct Youtuber
{
    char name[25];
    int sub;
};

int main()
{
    struct Youtuber kanal1 = {"Kafalar", 500};
    struct Youtuber kanal2 = {"DeliMiNe", 800};
    struct Youtuber kanal3 = {"Elraen", 7800};
    struct Youtuber kanal4 = {"Cordiceps", 1200};

    struct Youtuber kanallar[] = {
        kanal1,
        kanal2,
        kanal3,
        kanal4};
    for (int i = 0; i < sizeof(kanallar) / sizeof(kanallar[0]); i++)
    {
        printf("Kanal ismi : %s\nKanal Abonesi : %d\n\n", kanallar[i].name, kanallar[i].sub);
    }

    return 0;
}