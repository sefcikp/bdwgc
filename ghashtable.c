/*
 * The file was copy pasted from mono source,
 * but the code is completely different, basically a .net hashtable
 * designed for allocate once usage, because it is modified during world stop.
 */
#include <math.h>

#define G_N_ELEMENTS(s)      (sizeof(s) / sizeof ((s) [0]))

 /*
  * Hashtables
  */
typedef struct _GGHashTable GGHashTable;

typedef struct _Entry Entry;

struct _Entry {
	ptr_t _key;
	ptr_t _value;
	int   _next;
};

struct _GGHashTable {
	int* buckets;
	Entry* entries;
	int   capacity;
	int   freeIndex;
};

static const unsigned32 prime_tbl[] = {
	11, 19, 37, 73, 109, 163, 251, 367, 557, 823, 1237,
	1861, 2777, 4177, 6247, 9371, 14057, 21089, 31627,
	47431, 71143, 106721, 160073, 240101, 360163,
	540217, 810343, 1215497, 1823231, 2734867, 4102283,
	6153409, 9230113, 13845163,
	20000003, 30000001, 45000017, 67000019, 100000007
};

static GC_bool
test_prime (int x)
{
	if ((x & 1) != 0) {
		int n;
		for (n = 3; n< (int)sqrt (x); n += 2) {
			if ((x % n) == 0)
				return FALSE;
		}
		return TRUE;
	}
	// There is only one even prime - 2.
	return (x == 2);
}


unsigned32
gg_spaced_primes_closest (unsigned32 x)
{
	int i;
	
	for (i = 0; i < G_N_ELEMENTS (prime_tbl); i++) {
		if (x <= prime_tbl [i])
			return prime_tbl [i];
	}
	/* larger than the table: clamp to the largest prime */
	return prime_tbl [G_N_ELEMENTS (prime_tbl) - 1];
}

void
gg_hash_table_clear_inner(GGHashTable *hash)
{
	memset(hash->entries, 0, sizeof(*hash->entries)*hash->capacity);
	memset(hash->buckets, 0, sizeof(*hash->buckets)*hash->capacity);
	hash->freeIndex = 1;
}

void
gg_hash_table_clear(GGHashTable *hash)
{
	if (hash->freeIndex > 1)
	{
		gg_hash_table_clear_inner(hash);
	}
}


GGHashTable *
gg_hash_table_new (int capacity)
{
	GGHashTable *hash;

	hash = malloc(sizeof(GGHashTable));
	if (!hash)
		return NULL;
	hash->capacity = gg_spaced_primes_closest (capacity);
	hash->entries = malloc(sizeof(*(hash->entries)) * hash->capacity);
	hash->buckets = malloc(sizeof(*(hash->buckets)) * hash->capacity);
	if (!hash->entries || !hash->buckets)
	{
		free (hash->entries);
		free (hash->buckets);
		free (hash);
		return NULL;
	}

	gg_hash_table_clear_inner(hash);

	return hash;
}

#define HTFUNC(ptr_t) ((unsigned32)(ptr_t))

static int InlinedFind(GGHashTable *hash, ptr_t key)
{
	for (int i = hash->buckets[(HTFUNC(key) & 0x7FFFFFFF) % hash->capacity]; i != 0; i = hash->entries[i]._next)
	{
		if (hash->entries[i]._key == key)
		{
			return i;
		}
	}
	return 0;
}

static int CreateKeyEntry(GGHashTable *hash, ptr_t key)
{
	int index, bucket;

	/* table full: report failure instead of aborting (runs during world stop) */
	if (hash->freeIndex >= hash->capacity)
	{
		return 0;
	}
	index = hash->freeIndex;
	++hash->freeIndex;

	//make it new head of the bucket list
	bucket = (HTFUNC(key) & 0x7FFFFFFF) % hash->capacity;
	hash->entries[index]._next = hash->buckets[bucket];
	hash->entries[index]._key = key;
	hash->buckets[bucket] = index;
	return index;
}

/* Returns FALSE if the table is full and the key is not present. */
GC_bool
gg_hash_table_insert_replace (GGHashTable *hash, ptr_t key, ptr_t value)
{
	int index;
	
	index = InlinedFind(hash, key);
	if (index != 0)
	{
		hash->entries[index]._value = value;
		return TRUE;
	}

	index = CreateKeyEntry(hash, key);
	if (index == 0)
		return FALSE;
	hash->entries[index]._value = value;
	return TRUE;
}

GC_bool
gg_hash_table_try_get (GGHashTable *hash, ptr_t key, ptr_t *value)
{
	int i;
	i = InlinedFind(hash, key);
	if (i != 0)
	{
		*value = hash->entries[i]._value;
		return TRUE;
	}
	return FALSE;
}


void
gg_hash_table_destroy (GGHashTable *hash)
{
	free (hash->entries);
	free (hash->buckets);
	free(hash);
}

int
gg_hash_table_size(GGHashTable *hash)
{
	return hash->freeIndex - 1;
}

