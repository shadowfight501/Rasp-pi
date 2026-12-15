#include "uart.h"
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