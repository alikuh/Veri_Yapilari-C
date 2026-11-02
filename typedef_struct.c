#include <stdio.h>
#include <string.h>

typedef struct
{
    char nick[20];
    char password[20];
    int id;
} Login;

int main()
{
    Login User1 = {"Ali", "12345", 0};

    printf("%d\n%s\n%s", User1.id, User1.nick, User1.password);

    return 0;
}