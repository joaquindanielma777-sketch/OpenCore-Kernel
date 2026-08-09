void main() {
    char *video = (char*) 0xB8000;
    char *msg = "oshell v0.1 - OpenTinyOS\n";
    int i = 0;
    while (msg[i]) {
        video[i*2] = msg[i];
        video[i*2+1] = 0x07;
        i++;
    }
    while(1);
}
