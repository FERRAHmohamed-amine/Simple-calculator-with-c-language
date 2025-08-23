#include<stdio.h>
#include<stdbool.h>
int main() {
    char operation;
    int a , b ;
    float result;
    bool valid_operation = true;
    printf("Welcome to the Simple Calculator!\n");
    while(valid_operation){
        printf("which operation do you want to perform?\n");
        printf("press + for addition\n");
        printf("press - for subtraction\n");
        printf("press * for multiplication\n");
        printf("press / for division\n");
        scanf(" %c", &operation);
        valid_operation = operation != '+' && operation != '-' && operation != '*' && operation != '/'  ;
        if (valid_operation) printf("_____________________!!!!!!!!!!!!error!!!!!!!!!!!!______________________\n");
        
    }
    
    
    printf("now you must enter two natural numbers\n");
    printf("enter the first number\n");
    scanf("%d", &a);
    printf("enter the second number\n");
    scanf("%d", &b);
    //check the operation and perform the calculation
    if( operation == '+'){
         result = a + b;

    }
    if( operation == '-'){
         result = a - b;

    }
    if( operation == '*'){
         result = a * b;

    }
    if( operation == '/'){
         result = a / b;

    }

    printf("%d %c %d = %.1f ", a, operation, b , result);


    return 0;
}