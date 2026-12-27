// X CLIENT: server bayrog'i uchun GeoIP qidiruvi (build.yml ServerBrowser.cpp ichiga joylaydi).
// geoip4.dat formati (little-endian): "XCGEOIP2"(8) + u16 ccount + ccount*2 bayt CC +
//   u32 rcount + rcount*(u32 start, u8 idx). idx==255 -> bayroq yo'q. start bo'yicha saralangan.
// Bayroq rasmlari: cstrike/gfx/flags/<kichik cc>.png

static const char *XC_GeoLookup( unsigned int ip )
{
	static int loaded = 0;
	static const unsigned char *rec = 0;
	static const char *cc = 0;
	static int ccount = 0, rcount = 0;

	if( !loaded )
	{
		loaded = 1;
		int len = 0;
		const unsigned char *g = (const unsigned char *)EngFuncs::COM_LoadFile( "gfx/geoip4.dat", &len );
		if( g && len > 14 &&
			g[0] == 'X' && g[1] == 'C' && g[2] == 'G' && g[3] == 'E' &&
			g[4] == 'O' && g[5] == 'I' && g[6] == 'P' && g[7] == '2' )
		{
			const unsigned char *p = g + 8;
			ccount = p[0] | ( p[1] << 8 ); p += 2;
			cc = (const char *)p; p += ccount * 2;
			rcount = p[0] | ( p[1] << 8 ) | ( p[2] << 16 ) | ( (int)p[3] << 24 ); p += 4;
			rec = p;
			if( ccount <= 0 || rcount <= 0 || (int)( p - g ) + rcount * 5 > len )
				rec = 0;
		}
	}
	if( !rec )
		return 0;

	int lo = 0, hi = rcount - 1, res = -1;
	while( lo <= hi )
	{
		int mid = ( lo + hi ) >> 1;
		const unsigned char *r = rec + mid * 5;
		unsigned int start = r[0] | ( r[1] << 8 ) | ( r[2] << 16 ) | ( (unsigned int)r[3] << 24 );
		if( start <= ip ) { res = mid; lo = mid + 1; }
		else hi = mid - 1;
	}
	if( res < 0 )
		return 0;

	unsigned char idx = rec[res * 5 + 4];
	if( idx == 255 || idx >= ccount )
		return 0;

	static char out[3];
	out[0] = cc[idx * 2];
	out[1] = cc[idx * 2 + 1];
	out[2] = 0;
	return out;
}

// "1.2.3.4:27015" -> "gfx/flags/xx" (topilmasa out[0]=0)
static void XC_SetFlag( const char *ipstr, char *out, int outsz )
{
	out[0] = 0;

	unsigned int oct[4] = { 0, 0, 0, 0 };
	int oi = 0;
	bool any = false;
	for( const char *s = ipstr; *s && oi < 4; s++ )
	{
		if( *s >= '0' && *s <= '9' ) { oct[oi] = oct[oi] * 10 + ( *s - '0' ); any = true; }
		else if( *s == '.' ) { oi++; }
		else break; // ':' port yoki oxiri
	}
	if( oi < 3 || !any )
		return;
	if( oct[0] > 255 || oct[1] > 255 || oct[2] > 255 || oct[3] > 255 )
		return;

	unsigned int ip = ( oct[0] << 24 ) | ( oct[1] << 16 ) | ( oct[2] << 8 ) | oct[3];
	const char *cc = XC_GeoLookup( ip );
	if( !cc )
		return;

	char c0 = cc[0], c1 = cc[1];
	if( c0 >= 'A' && c0 <= 'Z' ) c0 += 32;
	if( c1 >= 'A' && c1 <= 'Z' ) c1 += 32;
	snprintf( out, outsz, "gfx/flags/%c%c", c0, c1 );
}
