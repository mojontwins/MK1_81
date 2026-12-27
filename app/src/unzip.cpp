// unzip.cpp - See unzip.h
// Copyleft 2026 The Mojon Twins

#include "unzip.h"
#include "files.h"
#include "i18n.h"

#include <zlib.h>

static unsigned get (const std::string &d, size_t p, int n) {
	unsigned v = 0;
	for (int i = n - 1; i >= 0; i --) v = v << 8 | (p + i < d.size () ? (unsigned char) d [p + i] : 0);
	return v;
}

bool unzip (const std::string &zip, const std::string &folder, std::string &err) {
	std::string d;
	if (!readFile (zip, d)) { err = tr ("can't open ") + zip; return false; }
	err = zip + tr (" is damaged");
	if (d.size () < 22) return false;

	// The list of files is at the end
	size_t e = d.size () - 22;
	while (e && get (d, e, 4) != 0x06054b50) e --;
	if (get (d, e, 4) != 0x06054b50) return false;
	unsigned n = get (d, e + 10, 2);
	size_t p = get (d, e + 16, 4);
	for (unsigned i = 0; i < n; i ++) {
		if (get (d, p, 4) != 0x02014b50) return false;
		unsigned method = get (d, p + 10, 2), crc = get (d, p + 16, 4), packed = get (d, p + 20, 4), size = get (d, p + 24, 4), len = get (d, p + 28, 2);
		size_t at = get (d, p + 42, 4);
		std::string name = d.substr (p + 46, len);
		p += 46 + len + get (d, p + 30, 2) + get (d, p + 32, 2);
		size_t slash = name.find ('/');
		if (slash != std::string::npos) name = name.substr (slash + 1);
		if (name.empty () || name.back () == '/') continue;
		if (name [0] == '/' || name.find ("..") != std::string::npos || name.find (':') != std::string::npos || name.find ('\\') != std::string::npos) return false;

		at += 30 + get (d, at + 26, 2) + get (d, at + 28, 2);
		if (at > d.size () || packed > d.size () - at || size > (64u << 20)) return false;
		std::string out (size, 0);
		if (method == 0) out = d.substr (at, size);
		else if (method == 8) {
			z_stream z = {};
			if (inflateInit2 (&z, -15) != Z_OK) return false;
			z.next_in = (Bytef *) d.data () + at; z.avail_in = packed;
			z.next_out = (Bytef *) &out [0]; z.avail_out = size;
			int r = inflate (&z, Z_FINISH);
			inflateEnd (&z);
			if (r != Z_STREAM_END || z.avail_out) return false;
		} else return false;
		if (crc32 (0, (const Bytef *) out.data (), (uInt) out.size ()) != crc) return false;
		if (!makeFolders (folder + "/" + name) || !writeFile (folder + "/" + name, out, err)) { err = tr ("can't write ") + folder + "/" + name; return false; }
	}
	err.clear ();
	return true;
}
