#include <stdio.h>
#include <string.h>

int main()
{
    char FirstName[10] = "Ali";
    char LastName[10] = "Kuh";
    char MyGirlFriendName[10] = "Esra";

    strcpy(FirstName, MyGirlFriendName);
    printf("%s\n%s", FirstName, LastName);

    return 0;
}