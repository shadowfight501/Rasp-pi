#include <stdint.h>
#include <stdarg.h>
volatile uint32_t *reg = (uint32_t*)0x3F201000;
volatile uint32_t *FR = (uint32_t*)0x3F201018;

void uart_putc(char c)
{
    while(FR[0] & 1<<5)
    {}
    reg[0] = c;
}
void uart_puts(const char* s)
{
    int counter = 0;
    while(s[counter] != '\0')
    {
        uart_putc(s[counter]);
        counter++;
    }   
}
void uart_puthex(uint64_t n)
{
    uart_puts("0x");
    int shift = 60,digit;
    while(shift > 0)
    {
        digit = (n >> shift & 15);
        shift -= 4;
        if(digit >= 10)
            uart_putc('A'+digit-10);
        else
            uart_putc('0'+digit);
    }
    
}
void uart_decimal(uint64_t n)
{
    char arr[20];
    int i =0;
    if (n == 0)
    {
        uart_putc('0');
        return;
    }
    while(n > 0)
    {
        arr[i] = n%10;
        n /= 10;
        i++;
    }
    i--;
    for(;i >= 0; i--)
    {
        uart_putc('0'+arr[i]);
    }
}


void kprintf(const char *fmt, ...)
{
    va_list args;
    va_start(args,fmt);
    for(int i = 0;fmt[i] != '\0';i++)
    {
      
        if(fmt[i] == '%' && fmt[i+1] != '\0')
        {
            switch(fmt[i+1])
            {
                case 'd':
                    uart_decimal( va_arg(args,int));
                    break;
                case 'x':
                     uart_puthex(va_arg(args,int));
                     break;
                case 's':
                    uart_puts(va_arg(args,const char*));
                    break;
                case 'c':
                    uart_putc(va_arg(args,int));
                    break;
                case '%':
                    uart_putc('%');
                    break;
                default:
                    uart_putc('%');
                    uart_putc(fmt[i+1]);
                    break;

            }
            i++;
        }
           
        else
        {
            uart_putc(fmt[i]);
        }   
    }
        va_end(args);
        
}

void kernel_main(){
    
    kprintf("plain text\n");
    kprintf("%d %x %s %c\n", 42, 255, "str", '!');
    kprintf("100%%\n");
    kprintf("end with %");


    while(1){}
}