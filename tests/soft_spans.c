/* cc -std=gnu11 -DYQ2OSTYPE='"Linux"' -DYQ2ARCH='"x86_64"'
 * -ffunction-sections -fdata-sections tests/soft_spans.c
 * -Wl,--gc-sections -lm -o build/soft-spans-tests && build/soft-spans-tests */
#include <assert.h>

#include "../src/client/refresh/soft/sw_edge.c"

static surf_t test_surfaces[3];
surf_t *surfaces = test_surfaces;
char shift_size = 20;

static void
check_spans(void (*generate)(void), qboolean backwards)
{
	espan_t spans[32];
	edge_t edges[4] = {0};

	memset(test_surfaces, 0, sizeof(test_surfaces));
	test_surfaces[1].key = backwards ? 0 : INT_MAX;
	test_surfaces[2].key = backwards ? 1 : 0;
	edge_head_u_shift20 = 0;
	edge_tail_u_shift20 = 100;
	span_p = spans;

	/* An unmatched trailing edge must not affect the next scanline. */
	edges[0].u = 5 << shift_size;
	edges[0].surfs[0] = 2;
	edges[0].next = &edge_tail;
	edge_head.next = &edges[0];
	current_iv = 0;
	test_surfaces[1].spanstate = 1;
	generate();
	assert(test_surfaces[2].spans == NULL);

	edges[0].u = 10 << shift_size;
	edges[0].surfs[0] = 0;
	edges[0].surfs[1] = 2;
	edges[0].next = &edges[1];
	edges[1].u = 40 << shift_size;
	edges[1].surfs[0] = 2;
	edges[1].next = &edge_tail;
	current_iv = 1;
	test_surfaces[1].spanstate = 1;
	generate();
	assert(test_surfaces[2].spans);
	assert(test_surfaces[2].spans->v == 1);
	assert(test_surfaces[2].spans->u == 10);
	assert(test_surfaces[2].spans->count == 30);

	/* Inverted edges on the same scanline must still cancel. */
	test_surfaces[2].spans = NULL;
	edges[0].u = 5 << shift_size;
	edges[0].surfs[0] = 2;
	edges[0].surfs[1] = 0;
	edges[1].u = 10 << shift_size;
	edges[1].surfs[0] = 0;
	edges[1].surfs[1] = 2;
	edges[1].next = &edges[2];
	edges[2].u = 20 << shift_size;
	edges[2].surfs[1] = 2;
	edges[2].next = &edges[3];
	edges[3].u = 40 << shift_size;
	edges[3].surfs[0] = 2;
	edges[3].next = &edge_tail;
	current_iv = 2;
	test_surfaces[1].spanstate = 1;
	generate();
	assert(test_surfaces[2].spans);
	assert(test_surfaces[2].spans->v == 2);
	assert(test_surfaces[2].spans->u == 20);
	assert(test_surfaces[2].spans->count == 20);
	assert(test_surfaces[2].spans->pnext == NULL);
}

int
main(void)
{
	check_spans(R_GenerateSpans, false);
	check_spans(R_GenerateSpansBackward, true);
	return 0;
}
