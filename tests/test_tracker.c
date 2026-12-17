/*
 * Unit tests for the light / dark logic. Run with: make test
 */
#include "../src/tracker.h"

#include <stdio.h>

static int failures = 0;

#define CHECK( cond ) \
  do \
  { \
    if ( !( cond ) ) \
    { \
      printf( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); \
      failures++; \
    } \
  } while ( 0 )

/* Feeds the same raw value n times, returns how many state changes it caused. */
static int feed( struct tracker *t, uint16_t raw, int n )
{
  int changes = 0;

  while ( n-- > 0 )
  {
    changes += tracker_sample( t, raw );
  }
  return changes;
}

static void test_conversion( void )
{
  CHECK( 0 == raw_to_clux( 0 ) );
  CHECK( 250 == raw_to_clux( 6 ) );          /* 6 / 2.4 = 2.5 lx */
  CHECK( 2730625 == raw_to_clux( 65535 ) );  /* 27306.25 lx */
}

static void test_parse_lux( void )
{
  uint32_t v = 0;

  CHECK( 0 == parse_lux( "2.1", &v ) && 210 == v );
  CHECK( 0 == parse_lux( "2", &v ) && 200 == v );
  CHECK( 0 == parse_lux( "0.55", &v ) && 55 == v );
  CHECK( 0 == parse_lux( ".5", &v ) && 50 == v );
  CHECK( 0 == parse_lux( "100.05", &v ) && 10005 == v );
  CHECK( 0 > parse_lux( "", &v ) );
  CHECK( 0 > parse_lux( ".", &v ) );
  CHECK( 0 > parse_lux( "2.", &v ) );
  CHECK( 0 > parse_lux( "2.123", &v ) );
  CHECK( 0 > parse_lux( "-1", &v ) );
  CHECK( 0 > parse_lux( "1,5", &v ) );
  CHECK( 0 > parse_lux( "2lx", &v ) );
}

/* Exact integer comparison at the boundary: 2.1 lx lies between raw 5 (2.08 lx) and 6 (2.5 lx). */
static void test_threshold_boundary( void )
{
  struct tracker t;

  tracker_init( &t, 210, 1 );
  CHECK( 1 == tracker_sample( &t, 5 ) && LIGHT_OFF == t.state );
  CHECK( 1 == tracker_sample( &t, 6 ) && LIGHT_ON == t.state );
}

static void test_debounce( void )
{
  struct tracker t;

  tracker_init( &t, 210, 4 );
  CHECK( LIGHT_UNKNOWN == t.state );

  /* first decision after 4 readings */
  CHECK( 0 == feed( &t, 0, 3 ) && LIGHT_UNKNOWN == t.state );
  CHECK( 1 == feed( &t, 0, 1 ) && LIGHT_OFF == t.state );
  CHECK( 0 == feed( &t, 0, 100 ) );

  /* short flashes do not count */
  CHECK( 0 == feed( &t, 1000, 3 ) );
  CHECK( 0 == feed( &t, 0, 1 ) );
  CHECK( 0 == feed( &t, 1000, 3 ) && LIGHT_OFF == t.state );

  /* 4 in a row switch on, exactly once */
  CHECK( 1 == feed( &t, 1000, 1 ) && LIGHT_ON == t.state );
  CHECK( 0 == feed( &t, 1000, 1000 ) );

  /* and off again */
  CHECK( 1 == feed( &t, 0, 4 ) && LIGHT_OFF == t.state );
}

static void test_reset( void )
{
  struct tracker t;

  tracker_init( &t, 210, 4 );
  feed( &t, 1000, 10 );
  CHECK( LIGHT_ON == t.state );

  /* after a sensor error the state is reported again, even if unchanged */
  tracker_reset( &t );
  CHECK( LIGHT_UNKNOWN == t.state );
  CHECK( 1 == feed( &t, 1000, 4 ) && LIGHT_ON == t.state );
}

int main( void )
{
  test_conversion();
  test_parse_lux();
  test_threshold_boundary();
  test_debounce();
  test_reset();

  if ( failures )
  {
    printf( "%d test(s) failed\n", failures );
    return 1;
  }
  printf( "all tests passed\n" );
  return 0;
}
