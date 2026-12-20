#include "bb10-address-input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static const char* BING="https://www.bing.com/search?q=%s";
static void expect(const char* input,BB10AddressKind kind,const char* url)
{
    char out[512];
    BB10AddressKind got=bb10_address_resolve(input,BING,out,sizeof(out));
    if(got!=kind || strcmp(out,url)){
        fprintf(stderr,"FAIL input=[%s] kind=%d url=[%s] expected kind=%d url=[%s]\n",input,got,out,kind,url);failures++;
    }
}
int main(void)
{
    /* Addresses */
    expect("example.com",BB10_ADDRESS_URL,"https://example.com");
    expect("  Example.COM/path?q=1#x  ",BB10_ADDRESS_URL,"https://Example.COM/path?q=1#x");
    expect("https://example.com/a b",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=https%3A%2F%2Fexample.com%2Fa+b");
    expect("http://example.com",BB10_ADDRESS_URL,"http://example.com");
    expect("HTTPS://example.com/",BB10_ADDRESS_URL,"HTTPS://example.com/");
    expect("m.baidu.com",BB10_ADDRESS_URL,"https://m.baidu.com");
    expect("example.com:8443/x",BB10_ADDRESS_URL,"https://example.com:8443/x");
    expect("localhost",BB10_ADDRESS_URL,"http://localhost");
    expect("localhost:8080/admin",BB10_ADDRESS_URL,"http://localhost:8080/admin");
    expect("192.168.1.1",BB10_ADDRESS_URL,"http://192.168.1.1");
    expect("192.0.2.19:8080",BB10_ADDRESS_URL,"http://192.0.2.19:8080");
    expect("[::1]:8080/",BB10_ADDRESS_URL,"http://[::1]:8080/");
    expect("\xe4\xbe\x8b\xe5\xad\x90.\xe4\xb8\xad\xe5\x9b\xbd",BB10_ADDRESS_URL,"https://\xe4\xbe\x8b\xe5\xad\x90.\xe4\xb8\xad\xe5\x9b\xbd");
    expect("xn--fsqu00a.xn--fiqs8s",BB10_ADDRESS_URL,"https://xn--fsqu00a.xn--fiqs8s"); /* digits in punycode TLD */
    /* Searches */
    expect("hello",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=hello");
    expect("hello world",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=hello+world");
    expect("\xe5\xa4\xa9\xe6\xb0\x94",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=%E5%A4%A9%E6%B0%94");
    expect("what is 1+1?",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=what+is+1%2B1%3F");
    expect("3.14",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=3.14");
    expect("1.2.3",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=1.2.3");
    expect("256.1.1.1",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=256.1.1.1");
    expect("a.b",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=a.b");
    expect("file.c",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=file.c");
    expect("-bad.com",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=-bad.com");
    expect("user@example.com",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=user%40example.com");
    /* Schemes that must never be opened from the address bar */
    expect("javascript:alert(1)",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=javascript%3Aalert%281%29");
    expect("data:text/html,<b>x</b>",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=data%3Atext%2Fhtml%2C%3Cb%3Ex%3C%2Fb%3E");
    expect("file:///etc/passwd",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=file%3A%2F%2F%2Fetc%2Fpasswd");
    expect("about:blank",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=about%3Ablank");
    expect("http://",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=http%3A%2F%2F");
    expect("http:///x",BB10_ADDRESS_SEARCH,"https://www.bing.com/search?q=http%3A%2F%2F%2Fx");
    /* Empty and invalid arguments */
    expect("",BB10_ADDRESS_NONE,"");
    expect("   \t ",BB10_ADDRESS_NONE,"");
    char small[10];
    if(bb10_address_resolve("example.com",BING,small,sizeof(small))!=BB10_ADDRESS_NONE || small[0]){fprintf(stderr,"FAIL small buffer\n");failures++;}
    char out[64];
    if(bb10_address_resolve("hello",NULL,out,sizeof(out))!=BB10_ADDRESS_NONE || out[0]){fprintf(stderr,"FAIL null template\n");failures++;}
    if(bb10_address_resolve("hello","https://x/?q=%s&r=%s",out,sizeof(out))!=BB10_ADDRESS_NONE){fprintf(stderr,"FAIL double marker\n");failures++;}
    if(bb10_address_resolve(NULL,BING,out,sizeof(out))!=BB10_ADDRESS_NONE){fprintf(stderr,"FAIL null input\n");failures++;}
    if(failures){fprintf(stderr,"%d failure(s)\n",failures);return EXIT_FAILURE;}
    puts("PASS address input host test");
    return EXIT_SUCCESS;
}
