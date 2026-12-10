.SUFFIXES: .C $(SUFFIXES)

CXX		= gcc
CXXINCLUDE	= -I../../include

CXXLIBS_Linux	= -L../../rita_lib/static -lrita -lm -lstdc++
CXXLIBS		= $(LINK____LINK_STYLE___) $(CXXLIBS_Linux)

CXXFLAGS	= -g

SRCS		= scheduler.c
OBJS		= $(SRCS:.c=.o)

TARGET		= scheduler

$(TARGET):	$(OBJS)
	$(CXX) -o $@ $(OBJS) $(CXXLIBS)

.c.o:
	$(CXX) -c $(CXXFLAGS) $(CXXINCLUDE) $<

clean:
	rm -f $(TARGET) $(OBJS) *core *bak *~

depend:
	makedepend $(CXXINCLUDE) $(SRCS)

