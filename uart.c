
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

