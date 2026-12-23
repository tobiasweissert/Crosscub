/* From whistle-esp32 nd_ledcmd.c, Apache-2.0. Only the UTF-8 helper is
 * retained; Crosscub does not include the LED parser or keyword lists. */
void nd_utf8_lower(char *s)
{
    unsigned char *p = (unsigned char *)s;
    while (*p) {
        if (*p >= 'A' && *p <= 'Z') {
            *p += 32;
        } else if (p[0] == 0xC3 && p[1] >= 0x80 && p[1] <= 0x9E && p[1] != 0x97) {
            p[1] += 0x20;
            p++;
        } else if ((p[0] == 0xC4 || p[0] == 0xC5) && p[1] >= 0x80 && p[1] <= 0xBF) {
            unsigned cp = ((p[0] & 0x1Fu) << 6) | (p[1] & 0x3Fu);
            int upper = ((cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17E))
                        ? (int)(cp & 1u) : !(cp & 1u);
            if (upper && cp != 0x138 && cp != 0x149) {
                cp++;
                p[0] = (unsigned char)(0xC0 | (cp >> 6));
                p[1] = (unsigned char)(0x80 | (cp & 0x3F));
            }
            p++;
        }
        if (*p) p++;
    }
}
