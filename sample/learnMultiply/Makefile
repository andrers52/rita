.SUFFIXES: .C $(SUFFIXES)

CXX		= gcc

CXXINCLUDE	= -I../../include


CXXLIBS_Linux	= -L../../rita_lib/static -lrita -lm -lstdc++
CXXLIBS		= $(LINK____LINK_STYLE___) $(CXXLIBS_Linux)

GCC_NO_BUG_FLAGS  = -fno-stack-protector

CXXFLAGS	= -g $(GCC_NO_BUG_FLAGS)

SRCS		= learnMultiply.c
OBJS		= $(SRCS:.c=.o)

TARGET		= learnMultiply

$(TARGET):	$(OBJS)
	$(CXX) -o $@ $(OBJS) $(CXXLIBS)

.c.o:
	$(CXX) -c $(CXXFLAGS) $(CXXINCLUDE) $<

clean:
	rm -f $(TARGET) $(OBJS) *core *bak *~

depend:
	makedepend $(CXXINCLUDE) $(SRCS)

