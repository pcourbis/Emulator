#include <string.h>
#include <stdio.h>

int main(void)
{

	int c;

	while((c=getchar())!=EOF)
	{
		if(c==0x0A) putchar(0x0D);
		putchar(c);
	}
	return 0;
}
